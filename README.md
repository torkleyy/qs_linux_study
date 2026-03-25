# Linux Case Study

## Task 1: C++ code analysis

Used environment:

```
$ clang -v
Apple clang version 17.0.0 (clang-1700.6.3.2)
Target: arm64-apple-darwin25.3.0
Thread model: posix
```

### Build instructions

```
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



