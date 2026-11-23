# Lock-Free vs. Lock-Based Concurrent Data Structures

OS-PRJ-08 is a C11 research project comparing lock-based and lock-free queues and
stacks under reproducible multi-threaded workloads.

## Status

- **Phase 1** — environment and architecture: complete and validated.
- **Phase 2** — lock-based implementations: complete and validated.
- **Phase 3** — fine-grained synchronization: complete and validated.

Implemented: mutex, TTAS and TTAS-with-exponential-backoff locks driving the
same linked-list queue and stack logic, plus a two-lock Michael-Scott-style
queue with independent head and tail locks. `make test` now runs three
correctness executables and a clearly labelled preliminary contention probe.
No lock-free structures, formal benchmark harness, benchmark data or
performance conclusions exist yet.

## Build and verify

On this host, builds must run inside the MSYS2 MinGW64 environment. From an
MSYS2 MinGW64 shell in the project directory:

```sh
make clean
make
make info
make test
make stress
```

From PowerShell:

```powershell
& C:\msys64\usr\bin\bash.exe -lc "export PATH=/mingw64/bin:/usr/bin:$PATH; cd '/c/Users/monik/Desktop/project/Lock-Free & Lock_based Concurrent Data Structure Implementation'; make clean; make; make info; make test"
```

`make test` runs the Phase 1 foundation test and the Phase 2 lock-based test.
The latter verifies mutual exclusion, FIFO/LIFO ordering and concurrent
no-loss/no-duplicate delivery for all three lock kinds.

Observed Phase 2/3 output:

```text
  mutex          PASS
  ttas           PASS
  ttas-backoff   PASS
Phase 2 lock-based checks: PASS (3/3 configurations)
Phase 3 two-lock queue correctness: PASS
Preliminary contention probe (not benchmark data):
  threads=1 mutex= 23819732 ops/s two-lock= 23806123 ops/s
  threads=2 mutex=  5203766 ops/s two-lock=  6402684 ops/s
  threads=4 mutex=  6325431 ops/s two-lock=  5709343 ops/s
  threads=8 mutex=  2952825 ops/s two-lock=  4206234 ops/s
```

The probe values are single-run observations on an unpinned heterogeneous-core
Windows host. They are **not** benchmark results and no speed claim is made
from them. See [docs/algorithms.md](docs/algorithms.md).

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
docs/     architecture, environment, algorithms, results
```

## Integrity policy

No placeholder benchmark results are generated. All reported values must come
from executed commands and recorded hardware/toolchain facts.
