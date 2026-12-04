#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <assert.h>
#include <stdio.h>

#include "ring_buf.h"

static ringbuf_t rb;
static uint8_t   storage[16];

int main(void) {
    /* Verify invalid capacity is rejected */
    assert(ringbuf_init(&rb, storage, 0) == false);
    assert(ringbuf_init(&rb, storage, 1) == false);
    printf("TEST PASSED: Invalid buffer capacities rejected\n");

    /* Initialize SPSC ring buffer with 16 bytes of total storage */
    printf("\n");
    assert(ringbuf_init(&rb, storage, sizeof(storage)) == true);

    /* We should have 15 bytes of usable storage because our pointers require
    one unused element to distinguish between a full and empty buffer */
    assert(rb.storage == storage);
    assert(rb.capacity == sizeof(storage));
    assert(atomic_load(&rb.rd_ptr) == storage);
    assert(atomic_load(&rb.wr_ptr) == storage);
    assert(ringbuf_get_free(&rb) == 15);
    assert(ringbuf_get_used(&rb) == 0);

    printf("TEST PASSED: Initialize SPSC ring buffer\n");
    printf("Capacity: %zu\n", rb.capacity);
    printf("Used space: %zu\n", ringbuf_get_used(&rb));
    printf("Free space: %zu\n", ringbuf_get_free(&rb));

    /* Verify atomic pointers are lock free */
    printf("\n");
    assert(atomic_is_lock_free(&rb.rd_ptr));
    assert(atomic_is_lock_free(&rb.wr_ptr));
    printf("TEST PASSED: All atomic pointers are lock-free\n");

    /* Test pushing into the ring buffer */
    printf("\n");
    assert(ringbuf_push(&rb, 10) == true);
    assert(atomic_load(&rb.wr_ptr) == &storage[1]);
    assert(atomic_load(&rb.rd_ptr) == &storage[0]);
    assert(ringbuf_get_used(&rb) == 1);
    assert(ringbuf_get_free(&rb) == 14);
    printf("TEST PASSED: Push 10 into ring buffer\n");
    printf("Write pointer is at index %td\n", atomic_load(&rb.wr_ptr) - storage);
    printf("Read pointer is at index %td\n", atomic_load(&rb.rd_ptr) - storage);
    printf("Used space: %zu\n", ringbuf_get_used(&rb));
    printf("Free space: %zu\n", ringbuf_get_free(&rb));

    assert(ringbuf_push(&rb, 20) == true);
    assert(atomic_load(&rb.wr_ptr) == &storage[2]);
    assert(atomic_load(&rb.rd_ptr) == &storage[0]);
    assert(ringbuf_get_used(&rb) == 2);
    assert(ringbuf_get_free(&rb) == 13);
    printf("TEST PASSED: Push 20 into ring buffer\n");
    printf("Write pointer is at index %td\n", atomic_load(&rb.wr_ptr) - storage);
    printf("Read pointer is at index %td\n", atomic_load(&rb.rd_ptr) - storage);
    printf("Used space: %zu\n", ringbuf_get_used(&rb));
    printf("Free space: %zu\n", ringbuf_get_free(&rb));

    /* Test popping from the ring buffer */
    printf("\n");
    uint8_t out;

    assert(ringbuf_pop(&rb, &out) == true);
    assert(out == 10);
    assert(atomic_load(&rb.wr_ptr) == &storage[2]);
    assert(atomic_load(&rb.rd_ptr) == &storage[1]);
    assert(ringbuf_get_used(&rb) == 1);
    assert(ringbuf_get_free(&rb) == 14);
    printf("TEST PASSED: Pop %d from ring buffer\n", out);
    printf("Write pointer is at index %td\n", atomic_load(&rb.wr_ptr) - storage);
    printf("Read pointer is at index %td\n", atomic_load(&rb.rd_ptr) - storage);
    printf("Used space: %zu\n", ringbuf_get_used(&rb));
    printf("Free space: %zu\n", ringbuf_get_free(&rb));

    /* Test FIFO property in ring buffer */
    printf("\n");
    assert(ringbuf_pop(&rb, &out) == true);
    assert(out == 20);  // 20 is the oldest unread byte
    assert(atomic_load(&rb.rd_ptr) == &storage[2]);
    assert(atomic_load(&rb.wr_ptr) == &storage[2]);
    assert(ringbuf_get_used(&rb) == 0);
    assert(ringbuf_get_free(&rb) == 15);
    printf("TEST PASSED: Pop %d from ring buffer\n", out);
    printf("TEST PASSED: FIFO property verified\n");
    printf("Write pointer is at index %td\n", atomic_load(&rb.wr_ptr) - storage);
    printf("Read pointer is at index %td\n", atomic_load(&rb.rd_ptr) - storage);
    printf("Used space: %zu\n", ringbuf_get_used(&rb));
    printf("Free space: %zu\n", ringbuf_get_free(&rb));

    /* Test popping from empty buffer */
    printf("\n");
    assert(ringbuf_pop(&rb, &out) == false);
    assert(atomic_load(&rb.rd_ptr) == &storage[2]);
    assert(atomic_load(&rb.wr_ptr) == &storage[2]);
    assert(out == 20);  // out remains unmodified
    assert(ringbuf_get_used(&rb) == 0);
    assert(ringbuf_get_free(&rb) == 15);
    printf("TEST PASSED: Popping from empty buffer\n");
    printf("Write pointer is at index %td\n", atomic_load(&rb.wr_ptr) - storage);
    printf("Read pointer is at index %td\n", atomic_load(&rb.rd_ptr) - storage);
    printf("Used space: %zu\n", ringbuf_get_used(&rb));
    printf("Free space: %zu\n", ringbuf_get_free(&rb));

    /* Populate the ring buffer, and test if the write pointer wraps around */
    printf("\n");
    for (uint8_t i = 0; i < 15; i++) {
        assert(ringbuf_push(&rb, i) == true);
        assert(ringbuf_get_used(&rb) == (size_t) i + 1);
        assert(ringbuf_get_free(&rb) == 14 - (size_t) i);
    }

    assert(ringbuf_get_used(&rb) == 15);
    assert(ringbuf_get_free(&rb) == 0);
    printf("TEST PASSED: Ring buffer populated\n");
    printf("Used space: %zu\n", ringbuf_get_used(&rb));
    printf("Free space: %zu\n", ringbuf_get_free(&rb));

    assert(atomic_load(&rb.wr_ptr) == &storage[1]);
    assert(atomic_load(&rb.rd_ptr) == &storage[2]);
    printf("TEST PASSED: Write pointer wraparound\n");
    printf("Write pointer is at index %td\n", atomic_load(&rb.wr_ptr) - storage);
    printf("Read pointer is at index %td\n", atomic_load(&rb.rd_ptr) - storage);

    /* Test pushing into a full ring buffer */
    printf("\n");
    assert(ringbuf_push(&rb, 255) == false);
    assert(atomic_load(&rb.wr_ptr) == &storage[1]);
    assert(ringbuf_get_used(&rb) == 15);
    assert(ringbuf_get_free(&rb) == 0);
    printf("TEST PASSED: Pushing into full buffer\n");

    /* Empty the ring buffer, and test if the read pointer wraps around */
    printf("\n");
    for (uint8_t i = 0; i < 15; i++) {
        assert(ringbuf_pop(&rb, &out) == true);
        assert(out == i);
        assert(ringbuf_get_used(&rb) == 14 - (size_t) i);
        assert(ringbuf_get_free(&rb) == (size_t) i + 1);
    }

    assert(ringbuf_get_used(&rb) == 0);
    assert(ringbuf_get_free(&rb) == 15);
    printf("TEST PASSED: Ring buffer emptied\n");
    printf("Used space: %zu\n", ringbuf_get_used(&rb));
    printf("Free space: %zu\n", ringbuf_get_free(&rb));

    assert(atomic_load(&rb.rd_ptr) == &storage[1]);
    assert(atomic_load(&rb.wr_ptr) == &storage[1]);
    printf("TEST PASSED: Read pointer wraparound\n");
    printf("Write pointer is at index %td\n", atomic_load(&rb.wr_ptr) - storage);
    printf("Read pointer is at index %td\n", atomic_load(&rb.rd_ptr) - storage);

    /* Test if repeated push and pop breaks the buffer */
    printf("\n");
    for (size_t i = 0; i < 10000; i++) {
        assert(ringbuf_push(&rb, (uint8_t) i) == true);
        assert(ringbuf_pop(&rb, &out) == true);
        assert(out == (uint8_t) i);
    }

    assert(ringbuf_get_used(&rb) == 0);
    assert(ringbuf_get_free(&rb) == 15);
    printf("TEST PASSED: 10000 repeated push and pop test\n");

    return 0;
}
