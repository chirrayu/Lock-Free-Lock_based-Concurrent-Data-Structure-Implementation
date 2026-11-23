# Lock-Free vs. Lock-Based Concurrent Data Structures

OS-PRJ-08 is a C11 research project comparing lock-based and lock-free queues and
stacks under reproducible multi-threaded workloads.

## Status

Phase 1 (environment and architecture) is complete and validated on the host
recorded in [docs/environment.md](docs/environment.md). The common status codes,
opaque queue/stack adapters, monotonic timing, CPU/cache-line discovery and
128-bit capability probe are in place. No algorithm implementations, benchmark
harness, benchmark data or performance claims exist yet.

## Build and verify

On this host, builds must run inside the MSYS2 MinGW64 environment. From an
MSYS2 MinGW64 shell in the project directory:

```sh
make clean
make
make info
make test
```

From PowerShell:

```powershell
& C:\msys64\usr\bin\bash.exe -lc "export PATH=/mingw64/bin:/usr/bin:$PATH; cd '/c/Users/monik/Desktop/project/Lock-Free & Lock_based Concurrent Data Structure Implementation'; make clean; make; make info; make test"
```

`make test` builds and runs `tests/test_foundation.c`, which starts all workers
at a pthread barrier, performs atomic increments, and verifies that no update
or thread slot was lost. `make info` prints the actually observed compiler,
CPU, cache-line and atomic-capability values.

## Atomics and platform notes

The verified host reports 8-byte atomics as lock-free and 16-byte atomics as
**not** lock-free, with and without `-mcx16`. Therefore future tagged-pointer
code will use a packed 64-bit pointer/tag representation, and any 128-bit path
must return `LF_UNSUPPORTED` rather than silently using a library lock.

This host is Windows; Linux-only metrics (`perf` counters, `sched_setaffinity`)
will be recorded as `N/A` here. The research target remains Linux x86-64, and
final performance claims require experiments on a documented Linux machine.

## Layout

```text
include/  public interfaces and shared types
src/      common utilities, locks, queues, stacks, memory, benchmark
tests/    correctness and stress executables
benchmarks/ experiment configurations
results/  raw data, processed tables, reports, graphs
analysis/ Pandas/Matplotlib processing
docs/     architecture, environment, methodology, results
```

## Integrity policy

No placeholder benchmark results are generated. All reported values must come
from executed commands and recorded hardware/toolchain facts.
