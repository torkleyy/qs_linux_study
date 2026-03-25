# Linux Case Study

## Task 1: C++ code analysis

Used environment:

```
$ clang -v
Apple clang version 17.0.0 (clang-1700.6.3.2)
Target: arm64-apple-darwin25.3.0
Thread model: posix
```

### Findings

- build fails: copy constructor used for atomic instead of constructor
- warning: unused parameters to main
- should prefer https://en.cppreference.com/w/cpp/chrono/steady_clock.html
  for time measurement
