#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdatomic.h>

#include "ring_buf.h"

bool ringbuf_init(ringbuf_t* rb, uint8_t* storage, size_t capacity) {
    /* Reject invalid capacities. cap = 0 causes undefined behavior, cap = 1 means every push will fail */
    if (capacity < 2) {
        return false;
    }
    rb->storage  = storage;
    rb->capacity = capacity;

    /* Initialize both read and write atomic pointers to storage */
    /* atomic_init() expects addrs of atomic obj and initial value */
    atomic_init(&(rb->rd_ptr), storage);
    atomic_init(&(rb->wr_ptr), storage);

    return true;
}

bool ringbuf_push(ringbuf_t* rb, uint8_t byte) {
    /* Create local copy of write pointers */
    /* atomic_load() expects addrs of atomic obj */
    uint8_t* wr      = atomic_load(&(rb->wr_ptr));
    uint8_t* next_wr = wr + 1;

    if (next_wr == rb->storage + rb->capacity) {
        next_wr = rb->storage;  // Wrap around
    }

    /* Leave one element open to distinguish between full and empty states */
    if (next_wr == atomic_load(&(rb->rd_ptr))) {
        return false; // Buffer full
    }

    *wr = byte;

    /* Update write pointer after success write */
    /* atomic_store() expects addrs of atomic obj and new value */
    atomic_store(&(rb->wr_ptr), next_wr);
    return true;
}

bool ringbuf_pop(ringbuf_t* rb, uint8_t* out) {
    /* Create local copy of read pointers */
    uint8_t* rd      = atomic_load(&(rb->rd_ptr));
    uint8_t* next_rd = rd + 1;

    if (next_rd == rb->storage + rb->capacity) {
        next_rd = rb->storage; // Wrap around
    }

    if (rd == atomic_load(&(rb->wr_ptr))) {
        return false;  // Buffer empty
    }

    *out = *rd;
    
    /* Update read pointer after successful read */
    atomic_store(&(rb->rd_ptr), next_rd);
    return true;
}

size_t ringbuf_get_used(const ringbuf_t* rb) {
    /* Create local copy of pointers */
    uint8_t* rd = atomic_load(&(rb->rd_ptr));
    uint8_t* wr = atomic_load(&(rb->wr_ptr));

    if (wr >= rd) {
        return (size_t) (wr - rd);
    }
    else {
        return rb->capacity - (size_t) (rd - wr);  // Used space = capacity - free space
    }
}

size_t ringbuf_get_free(const ringbuf_t* rb) {
    /* Create local copy of pointers */
    uint8_t* rd = atomic_load(&(rb->rd_ptr));
    uint8_t* wr = atomic_load(&(rb->wr_ptr));

    if (wr >= rd) {
        return rb->capacity - ringbuf_get_used(rb) - 1;  // Keep one slot empty
    }
    else {
        return (size_t) (rd - wr) - 1;
    }
}
