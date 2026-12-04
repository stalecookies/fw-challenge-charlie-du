#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdatomic.h>

typedef struct {
    uint8_t* _Atomic rd_ptr;  // Read pointer, consumer owned
    uint8_t* _Atomic wr_ptr;  // Write pointer, producer owned
    size_t   capacity;
    uint8_t* storage;
} ringbuf_t;

bool   ringbuf_init(ringbuf_t *rb, uint8_t *storage, size_t capacity);
bool   ringbuf_push(ringbuf_t *rb, uint8_t byte);   /* producer only */
bool   ringbuf_pop(ringbuf_t *rb, uint8_t *out);    /* consumer only */
size_t ringbuf_get_used(const ringbuf_t *rb);
size_t ringbuf_get_free(const ringbuf_t *rb);
