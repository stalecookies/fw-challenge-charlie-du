#define _POSIX_C_SOURCE 200809L

#include "mutex.h"
#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define LOW_PRIORITY    15
#define MEDIUM_PRIORITY 25
#define HIGH_PRIORITY   35

#define HIGH_DELAY_MS   100
#define MEDIUM_DELAY_MS 200

/* Struct for recording thread events */
typedef struct {
    double time;
    const char *message;
    int priority;
} event_t;

static mutex_t mutex;
static double start_time;

/* Timestamps for when each event occurs */
static double low_lock, low_unlock;
static double high_attempt, high_lock, high_done;
static double medium_sleep, medium_start, medium_done;
static int    low_before, low_boosted, low_after;

/* Helper and thread function declarations */
static void check(int rc, const char *operation);
static double clock_ms(clockid_t clock_id);
static double elapsed_ms(void);
static void sleep_ms(int ms);
static void busy_work(int ms);
static int get_priority(void);
static void *low_thread(void *arg);
static void *medium_thread(void *arg);
static void *high_thread(void *arg);
static void create_thread(pthread_t *thread, void *(*func)(void *), int priority);
static int compare_events(const void *a, const void *b);

int main(void)
{
    /* Declare threads */
    pthread_t low, medium, high;

    /* Initialize mutex and timer */
    check(mutex_init(&mutex), "mutex_init");

    start_time = clock_ms(CLOCK_MONOTONIC);

    /* Create threads with different priorities */
    create_thread(&high, high_thread, HIGH_PRIORITY);
    create_thread(&medium, medium_thread, MEDIUM_PRIORITY);
    create_thread(&low, low_thread, LOW_PRIORITY);

    /* Wait for all threads to finish */
    check(pthread_join(low, NULL), "join LOW");
    check(pthread_join(high, NULL), "join HIGH");
    check(pthread_join(medium, NULL), "join MEDIUM");

    printf("Priority inheritance: %s\n\n", ENABLE_INHERITANCE ? "ENABLED" : "DISABLED");

    /* Store recorded events */
    event_t events[] = {
        {low_lock,     "LOW acquired mutex",              low_before},
        {high_attempt, "HIGH attempted to acquire mutex", -1},
        {low_unlock,   "LOW about to unlock",             low_boosted},
        {high_lock,    "HIGH acquired mutex",             -1},
        {high_done,    "HIGH released mutex",             -1},
        {medium_start, "MEDIUM started work",             -1},
        {medium_done,  "MEDIUM finished work",            -1}
    };

    size_t count = sizeof(events) / sizeof(events[0]);

    /* Sort events in chronological order */
    qsort(events, count, sizeof(event_t), compare_events);

    /* Display recorded events */
    for (size_t i = 0; i < count; i++) {
        printf("[%8.2f ms] %s", events[i].time, events[i].message);

        if (events[i].priority != -1) {
            printf(" (priority = %d)", events[i].priority);
        }

        printf("\n");
    }

    /* Display recorded priority, hold and wait time */

    printf("\nLOW restored priority = %d\n", low_after);

    printf("LOW-priority thread mutex hold time: %.2f ms\n", low_unlock - low_lock);

    printf("HIGH-priority thread mutex wait time: %.2f ms\n\n\n\n", high_lock - high_attempt);

    /* Destroy mutex */
    check(mutex_destroy(&mutex), "mutex_destroy");

    return 0;
}

/* Check pthread and utex return codes */
static void check(int rc, const char *operation)
{
    if (rc != 0) {
        fprintf(stderr, "%s: %s\n", operation, strerror(rc));
        exit(EXIT_FAILURE);
    }
}

/* Read clock's current time in ms */
static double clock_ms(clockid_t clock_id)
{
    struct timespec now;

    if (clock_gettime(clock_id, &now) == -1) {
        check(errno, "clock_gettime");
    }

    return now.tv_sec * 1000.0 + now.tv_nsec / 1000000.0;
}

/* Calculate elapsed time since the start of the test */
static double elapsed_ms(void)
{
    return clock_ms(CLOCK_MONOTONIC) - start_time;
}

/* Suspend the calling thread for the specified time */
static void sleep_ms(int ms)
{
    struct timespec delay = {
        .tv_sec = ms / 1000,
        .tv_nsec = (ms % 1000) * 1000000L
    };

    while (nanosleep(&delay, &delay) == -1) {  // If interrupted, resume sleeping for remaining duration
        if (errno != EINTR) {
            check(errno, "nanosleep");
        }
    }
}

/* Simulate a thread performing computational work for specified CPU time */
static void busy_work(int ms)
{
    double start = clock_ms(CLOCK_THREAD_CPUTIME_ID);

    while (clock_ms(CLOCK_THREAD_CPUTIME_ID) - start < ms) {
        for (volatile unsigned int i = 0; i < 10000; i++) {
        }
    }
}

/* Retrieve current thread's scheduling priority */
static int get_priority(void)
{
    int policy;
    struct sched_param param;

    check(pthread_getschedparam(pthread_self(), &policy, &param),
          "pthread_getschedparam");

    return param.sched_priority;
}

/* Low-priority thread */
static void *low_thread(void *arg)
{
    (void)arg;

    check(mutex_lock(&mutex), "LOW lock");

    low_lock = elapsed_ms();
    low_before = get_priority();

    /* Perform computational work while holding the mutex */
    busy_work(350);

    /* Check inherited priority before releasing mutex */
    low_boosted = get_priority();
    low_unlock = elapsed_ms();

    check(mutex_unlock(&mutex), "LOW unlock");

    /* Check whether original priority has been restored */
    low_after = get_priority();

    return NULL;
}

/* Medium-priority thread */
static void *medium_thread(void *arg)
{
    (void)arg;

    /* Give high-priority thread time to attempt acquiring the mutex */
    medium_sleep = elapsed_ms();
    sleep_ms(MEDIUM_DELAY_MS);

    medium_start = elapsed_ms();

    /* Perform computational work */
    busy_work(250);

    medium_done = elapsed_ms();

    return NULL;
}

/* High-priority thread */
static void *high_thread(void *arg)
{
    (void)arg;

    /* Give low-priority thread time to acquire the mutex first */
    sleep_ms(HIGH_DELAY_MS);

    high_attempt = elapsed_ms();

    check(mutex_lock(&mutex), "HIGH lock");

    high_lock = elapsed_ms();

    busy_work(50);

    check(mutex_unlock(&mutex), "HIGH unlock");

    high_done = elapsed_ms();

    return NULL;
}

/* Create a real-time thread */
static void create_thread(pthread_t *thread, void *(*func)(void *), int priority) {
    pthread_attr_t attr;

    struct sched_param param = {
        .sched_priority = priority
    };

    check(pthread_attr_init(&attr),
          "pthread_attr_init");

    check(pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED),
          "pthread_attr_setinheritsched");

    check(pthread_attr_setschedpolicy(&attr, SCHED_FIFO),
          "pthread_attr_setschedpolicy");

    check(pthread_attr_setschedparam(&attr, &param),
          "pthread_attr_setschedparam");

    check(pthread_create(thread, &attr, func, NULL),
          "pthread_create");

    check(pthread_attr_destroy(&attr),
          "pthread_attr_destroy");
}

/* Compare events by timestamp in ascending order */
static int compare_events(const void *a, const void *b)
{
    const event_t *e1 = a;
    const event_t *e2 = b;

    if (e1->time < e2->time) {
        return -1;
    }
    else if (e1->time > e2->time) {
        return 1;
    }

    return 0;
}