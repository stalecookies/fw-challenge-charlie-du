#define _POSIX_C_SOURCE 200809L

#include "mutex.h"
#include <errno.h>
#include <sched.h>
#include <stdlib.h>

/* Struct represents a thread waiting to acquire the mutex */
struct mutex_waiter {
    pthread_t      thread;
    int            priority;
    bool           granted;
    pthread_cond_t ready;
    mutex_waiter_t *next;
};

/* Abort program if internal synchronization operation fails */
static void require_success(int rc)
{
    if (rc != 0) {
        abort();
    }
}

/* Change the scheduling priority of a thread */
static int set_priority(pthread_t thread, int priority)
{
    struct sched_param param = {  // Provided by POSIX for scheduling
        .sched_priority = priority
    };

    return pthread_setschedparam(thread, SCHED_FIFO, &param);
}

/* Insert a thread into the waiting queue (priority-ordered) */
static void enqueue_waiter(mutex_t *mutex,
                           mutex_waiter_t *waiter)
{
    struct mutex_waiter **position = &mutex->waiters;

    /* Keep searching until we find thread with lower priority than one we are inserting */
    while (*position != NULL && (*position)->priority >= waiter->priority) {
        position = &(*position)->next;
    }

    /* Insert new waiter */
    waiter->next = *position;
    *position    = waiter;
}

/* Assign ownership of the mutex to a thread */
static void assign_owner(mutex_t *mutex,
                         pthread_t thread,
                         int priority)
{
    mutex->locked       = true;
    mutex->owner        = thread;
    mutex->og_priority  = priority;
    mutex->eff_priority = priority;
}

/* Initialize mutex */
int mutex_init(mutex_t *mutex)
{
    int rc = pthread_mutex_init(&mutex->guard, NULL);
    if (rc != 0) {  // Fail, return error code
        return rc;
    }

    mutex->locked       = false;
    mutex->og_priority  = 0;
    mutex->eff_priority = 0;
    mutex->waiters      = NULL;

    return 0;
}

int mutex_lock(mutex_t *mutex)
{
    pthread_t self = pthread_self();  // Get identifier of current executing thread
    struct sched_param param;
    int policy;

    /* Retrieve the calling thread's priority */
    int rc = pthread_getschedparam(self, &policy, &param);

    if (rc != 0) {
        return rc;
    }

    /* Require real-time FIFO scheduling */
    if (policy != SCHED_FIFO) {
        return ENOTSUP;
    }

    int priority = param.sched_priority;

    /* Protect internal mutex state from concurrent access */
    rc = pthread_mutex_lock(&mutex->guard);

    if (rc != 0) {
        return rc;
    }

    /* If mutex is available, acquire it immediately */
    if (!mutex->locked) {
        assign_owner(mutex, self, priority);
        require_success(pthread_mutex_unlock(&mutex->guard));
        return 0;
    }

    /* Check whether thread attempting to acquire mutex already owns it */
    if (pthread_equal(mutex->owner, self)) {
        require_success(pthread_mutex_unlock(&mutex->guard));
        return EDEADLK;
    }

    /* Initialize a waiter for the current thread */
    mutex_waiter_t waiter = {
        .thread   = self,
        .priority = priority,
        .granted  = false,
        .next     = NULL
    };

    rc = pthread_cond_init(&waiter.ready, NULL);

    if (rc != 0) {
        require_success(pthread_mutex_unlock(&mutex->guard));
        return rc;
    }

    /* Implement priority inheritance */
    if (ENABLE_INHERITANCE && priority > mutex->eff_priority) {

        rc = set_priority(mutex->owner, priority);

        if (rc != 0) {
            require_success(pthread_cond_destroy(&waiter.ready));
            require_success(pthread_mutex_unlock(&mutex->guard));
            return rc;
        }

        mutex->eff_priority = priority;
    }

    /* Add current thread to the waiting queue */
    enqueue_waiter(mutex, &waiter);

    /* Block until ownership is granted */
    while (!waiter.granted) {
        require_success(
            pthread_cond_wait(&waiter.ready, &mutex->guard)
        );
    }

    /* Release guard and clean up waiter */
    require_success(pthread_mutex_unlock(&mutex->guard));
    require_success(pthread_cond_destroy(&waiter.ready));

    return 0;
}

int mutex_unlock(mutex_t *mutex)
{
    pthread_t self = pthread_self();

    int rc = pthread_mutex_lock(&mutex->guard); // acquire guard

    if (rc != 0) {
        return rc;
    }

    /* Verify that the calling thread owns the mutex */
    if (!mutex->locked || !pthread_equal(mutex->owner, self)) {
        require_success(pthread_mutex_unlock(&mutex->guard));
        return EPERM;
    }

    /* Save the current owner's original priority */
    int original = mutex->og_priority;
    bool boosted = mutex->eff_priority != original;

    /* Check whether any threads are waiting */
    if (mutex->waiters != NULL) {
        mutex_waiter_t *next = mutex->waiters;  // Select highest priority waiting thread

        mutex->waiters = next->next;  // Remove waiter from queue

        assign_owner(mutex, next->thread, next->priority); // Transfer ownership to waiter
        next->granted = true;

        require_success(pthread_cond_signal(&next->ready)); // Wake the thread
    } 
    /* No waiting threads, so release the mutex */
    else {
        mutex->locked = false;
    }

    require_success(pthread_mutex_unlock(&mutex->guard));

    /* Restore the previous owner's original priority */
    if (boosted) {
        return set_priority(self, original);
    }

    return 0;
}

/* Destroy the mutex */
int mutex_destroy(mutex_t *mutex)
{
    /* If mutex still in use, do not destroy */
    if (mutex->locked || mutex->waiters != NULL) {
        return EBUSY;
    }
    return pthread_mutex_destroy(&mutex->guard);
}
