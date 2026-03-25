# Linux Case Study

## Task 1: C++ code analysis

Used environment:

```bash
$ clang -v
Apple clang version 17.0.0 (clang-1700.6.3.2)
Target: arm64-apple-darwin25.3.0
Thread model: posix
```

### Build instructions

```bash
clang++ -std=c++20 -Wall -Wextra -pedantic cpp_task.cpp -o cpp_task
```

### Code explanation

The code uses the C++ standard library and chrono to implement
a multi-threaded program, with two threads being spawned in
addition to the main thread.

It uses the portable, recommended pattern of a boolean flag
to indicate when the threads should come to an end, relying
on the cooperation of the the threads (that is, they should
only perform some work within one iteration of the loop).
Otherwise, the process might not get cleaned up.

The program does nothing but increment two counters in the two threads.
The counters are initialized in the main thread, then each
thread increments just one of the counters; after the threads
execution (when both of them were successfully `join()`ed),
the counter is read from the main thread.

The counter is shared to the thread by reference, which looks
suspicious, but is correct since it's essentially owned by the
the thread while it's running, and the read is only performed
after the thread has ended. Care must be taken not to add any
readers or writers to that data, as it could lead to a data race.
In that case, an atomic should be used instead.

The stop is initiated by one thread's worker returning `true`.
In that case, all threads managed by `StartThread` will be stopped
after completing their current iteration.
Only thread 2 has an end condition, which will be triggered after
5 seconds plus delay from the system's scheduler.
This gives the first thread time to run three times (for 6s).
Thus, the program will print the counter values as expected:

```
C1: 3 C2: 5
```

The timeout which is implemented as a secondary stop condition will not be
triggered.

### Findings

- build fails: copy constructor used for atomic instead of constructor
- warning: unused parameters to main
- should prefer https://en.cppreference.com/w/cpp/chrono/steady_clock.html
  for time measurement
- nit: `StartThread` could return
  the thread instead of assigning to a reference
  (or, even better, be refactored to a `WorkerLoop` function
   which seems more composable and avoids the issue of recapturing
   variables in another lambda)
- SAFETY: `StartThread` incorrectly captures temporary variables
  by reference. Both `Process` and `timeout` do not outlive the
  lifetime of the thread, and thus are dangling references.
  Lambda should pass by value except for the shared atomic flag (`running`).
- nit: should use explicit capture for lambdas


## Task 2: Python matrix rotation

The code is wrong because it overwrites values before they're
read. Since we're essentially swapping values, some temporary
storage is needed.

The simplest fix is to use deepcopy to create a backup of the matrix
and then just assign the correct values like before. This defeats
the purpose of "in place" rotation, but keeps the same signature.
My preferred, more elegant solution is to use list comprehension to create
the new matrix directly.

Alternatively, for truly in place transformation one needs to identify
the swaps necessary in the matrix. By ordering the swaps correctly,
it is sufficient to just use a single temporary variable.
However, given the complexity of this solution and python's inefficiency,
I don't recommend this solution. Benchmarks would be necessary to
prove it actually runs faster.

All three solutions are provided in the code.

## Task 3: C++ UDP communication

The task was to design a C++ class offering functions to send
UDP packets immediately, scheduled and recurring with a delay / interval
of 1..255 seconds.

I made the following design decisions:

- There was no requirement for cross-platform support, so I used the
  Unix socket API.
- Error handling is complex for anything that is not immediate,
  so I limited it to checking of the inputs (IP can be parsed correctly).
  Other errors are simply logged.
- An alternative approach would be to return tokens that can be queried
  for sending statistics and last error.
- A single thread is enough to implement scheduling; a min-heap is used
  to manage the send jobs, ordered by their expiration time
- Most state is owned by the worker thread, only the jobs are shared
  using a mutex
- "Immediate sending" still goes through the worker thread so the same
  code path and ordering is used

### Usage

```bash
$ clang++ -std=c++20 -Wall -Wextra -pedantic udp_sender.cpp -o udp_sender
$ ./udp_sender
```

The `main` function was directly included for demo purposes, and
the program prints to `stdout` for the same reason.

### Caveats

Depending on the use and scale this is used in,
the design may not be sufficient:

- Immediate sending has more latency than necesary and allocates
  memory. If this is an issue, `sendto` should be used directly
  in the calling thread.
- Min-heaps are not state of the art for managing a huge number of
  timers; this could be improved with a timer wheel. 
- There is no way to cancel a send job but to destroy the entire
  object and all the jobs with it

