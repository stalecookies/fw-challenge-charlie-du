#pragma once

#include <pthread.h>
#include <stdbool.h>

#ifndef ENABLE_INHERITANCE
#define ENABLE_INHERITANCE 1
#endif

typedef struct mutex_waiter mutex_waiter_t;  // Forward decl. of waiting thread struct; full def in mutex.c

typedef struct {
    pthread_mutex_t guard;
    bool            locked;
    pthread_t       owner;
    int             og_priority;
    int             eff_priority;
    mutex_waiter_t  *waiters;
} mutex_t;

int mutex_init(mutex_t *mutex);
int mutex_lock(mutex_t *mutex);
int mutex_unlock(mutex_t *mutex);
int mutex_destroy(mutex_t *mutex);
