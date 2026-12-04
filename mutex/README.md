# Mutex with Priority Inheritence
## Priority inversion (answer to question)
Priority inversion is when a HIGH thread is blocked while waiting for a mutex held by a LOW thread, which contradicts the intended priority ordering of a scheduler. The HIGH thread then has to wait for the LOW thread to release the mutex
before it can run. This is even more problematic when a MED thread that doesn't need the mutex preempts the
LOW thread, so now the LOW thread cannot release the mutex until the MED thread is finished. Now, the wait time of the HIGH thread depends on the MED thread. Priority inheritance resolves this issue by temporarily raising the priority of the mutex owner to match the HIGHEST-priority waiter, so now an intermediate-priority thread will not preempt the mutex owner. This does not mean the HIGH thread will run immediately. The HIGH thread still has to wait for the the LOW thread to finish its critical section and release the mutex, but the HIGH thread's wait time can no longer be extended by say, the MED thread. Once the mutex is released, the owner's original priority level is restored, and mutex ownership is transferred to the HIGHEST-priority waiter.

## Overview
I implemented this priority-inheritance mutex using POSIX (pthreads) with the
SCHED_FIFO scheduling policy. The test in main.c runs in a Linux Docker on MacOS
and is restricted to one logical CPU. The commands for running the test is shown below.

## Testing
The test creates LOW, MED, and HIGH-priority threads. Each thread simulates computational work using a loop so that threads compete for CPU time and priority inversion can be observed. The HIGH and MED-priority threads are initially suspended, allowing the LOW-priority thread to acquire the mutex. The HIGH-priority thread then attempts to acquire the mutex, triggering priority inheritance when enabled. The MED-priority thread does not acquire the mutex and instead performs regular computational work. The test is performed with priority inheritance both enabled and disabled.

There is a limitation in the current test because it only verifies priority inheritence with one waiter. If the test were modified so that MED and HIGH attempted to acquire the mutex in that order, the expected behavior is that LOW would first inherit MED's priority and then HIGH's priority. I used a single waiter so that I could clearly demonstrate preemption and how priority inheritence prevents that.

## Testing output
- Mutex acquisition, acquisition attempt, and release times
- MED-priority thread's workload start and completion times
- LOW-priority thread's original, inherited, and restored scheduling priorities
- LOW-priority thread's mutex hold time
- HIGH-priority thread's mutex wait time

## Build and run
Run the following commands from the current directory with Docker running.
```bash
# Launch Linux Docker container
docker run --rm -it \
    --cpuset-cpus=0 \
    --cap-add=SYS_NICE \
    --ulimit rtprio=99 \
    -v "$(pwd):/workspace" \
    -w /workspace \
    gcc:14 bash

# Verify environment
ls
uname -s
grep Cpus_allowed_list /proc/self/status
chrt -f 40 true

# Compile with priority inheritance enabled
gcc -std=c11 -Wall -Wextra -pthread main.c mutex.c -o test_enabled

# Compile with priority inheritance disabled
gcc -std=c11 -Wall -Wextra -pthread -DENABLE_INHERITANCE=0 main.c mutex.c -o test_disabled

# Run tests and save outputs
(./test_disabled; ./test_enabled) | tee mutex_output.txt

# Exit Docker container
exit
```