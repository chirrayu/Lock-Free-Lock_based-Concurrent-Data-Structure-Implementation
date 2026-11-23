# Architecture

The project is divided into interfaces, algorithms, memory reclamation,
benchmarking, tests, and analysis:

```text
include/  -> stable public interfaces and shared types
src/      -> common utilities, locks, queues, stacks, memory, benchmark
tests/    -> independent correctness and stress executables
benchmarks/ -> experiment configurations and orchestration
results/  -> immutable raw data plus derived reports and graphs
analysis/ -> Pandas/Matplotlib processing
docs/     -> algorithms, methodology, and reproducibility notes
```

The common queue and stack adapters keep benchmark code independent of the
underlying algorithm. Operation results distinguish success, empty state,
invalid input, allocation failure, and unsupported hardware.

The utility layer provides monotonic time, online-CPU discovery, cache-line
size discovery, and a runtime 128-bit atomic capability check. The common
library is built as `build/liblfcommon.a`; the Phase 1 executables
`build/test_foundation` and `build/lf_info` link against it.

Thread pinning, CPU-time accounting, performance counters and sanitizer runs are
platform-specific. They will be isolated behind small adapters so the same
benchmark source can compile on Linux (the research target) and on the
verified Windows/MSYS2 development host, with unavailable metrics reported as
`N/A` instead of being simulated. See [environment.md](environment.md) for
observed capabilities.
