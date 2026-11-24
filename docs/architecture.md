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
size discovery, and a runtime 128-bit atomic capability check. The memory layer
adds per-structure hazard-pointer domains and packed tagged pointers. A hazard
slot is leased for one operation and released on every exit path; its domain
has 64 slots with two hazard pointers each, and each thread's TLS cache uses
round-robin eviction when it fills. The common library is built as
`build/liblfcommon.a`; the current executables `build/test_foundation`,
`build/lf_info`, `build/test_lock_based`, `build/test_two_lock_queue`,
`build/test_lock_free` and `build/test_edge_cases` link against it.

Thread pinning, CPU-time accounting, performance counters and sanitizer runs are
platform-specific. They will be isolated behind small adapters so the same
benchmark source can compile on Linux (the research target) and on the
verified Windows/MSYS2 development host, with unavailable metrics reported as
`N/A` instead of being simulated. See [environment.md](environment.md) for
observed capabilities.
