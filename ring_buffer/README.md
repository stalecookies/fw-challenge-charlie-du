# SPSC Ring Buffer
## Overview
I implemented this fixed-capacity, lock-free, interrupt-safe SPSC ring buffer using read and write pointers. The read pointer is modified exclusively by the consumer, and the write pointer is modified exclusively by the producer. I used atomic types and functions from stdatomic.h to access and update the read and write pointers. One slot is intentionally unused in storage so the program can distinguish between a full and empty buffer.

The SPSC structure ensures that the producer and consumer never modify the same pointer. Atomic operations ensure that pointer updates and access are indivisible and maintain proper memory ordering. I also used local pointers in each function to calculate the next read or write position before updating the shared read and write pointers, ensuring that intermediate states are not exposed. These design choices allow the buffer to operate without mutexes and is ISR-safe.

## Testing
I used assert() and printf() statements in main.c to verify the functionality of the ring buffer and display test results, as well as the pointer indices, free space, and used space after each operation. The following tests were performed:

- Ring buffer initialization (reject invalid capacity like 0 and 1)
- Lock-free atomic pointers
- Push operation
- Pop operation
- FIFO ordering
- Empty buffer handling
- Full buffer handling
- Read pointer wraparound
- Write pointer wraparound
- Buffer integrity after 10,000 push and pop operations
