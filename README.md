# Lock-Free vs. Lock-Based Concurrent Data Structures

OS-PRJ-08 is a C11 research project comparing lock-based and lock-free queues and
stacks under reproducible multi-threaded workloads.

## Status

- **Phase 1** — environment and architecture: complete and validated.
- **Phase 2** — lock-based implementations: complete and validated.
- **Phase 3** — fine-grained synchronization: complete and validated.
- **Phase 4** — lock-free structures and reclamation: complete and validated.

Implemented: mutex, TTAS and TTAS-with-exponential-backoff locks; a two-lock
Michael-Scott-style queue; and eight lock-free queue/stack variants using
deferred retirement, hazard pointers and packed 64-bit tagged pointers. `make
test` runs four correctness executables, including a mixed push/pop stress for
lock-free reclamation, plus a clearly labelled preliminary contention probe.
No formal benchmark harness, benchmark data or performance conclusions exist
yet.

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

`make test` runs the foundation test, the Phase 2 lock-based suite, the Phase 3
two-lock suite, and the Phase 4 lock-free suite. The lock-free suite checks
FIFO/LIFO ordering, no-loss/no-duplicate delivery, and overlapping mixed
push/pop workloads for all eight variants.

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

Observed Phase 4 output:

```text
128-bit atomics lock-free on this host: no
  treiber-deferred     PASS
  treiber-hp           PASS
  tagged-treiber       PASS
  tagged-treiber-hp    PASS
  ms-deferred          PASS
  ms-hp                PASS
  tagged-ms            PASS
  tagged-ms-hp         PASS
Phase 4 lock-free checks: PASS (8/8 configurations)
```

These are correctness results only. Hazard-pointer reclamation uses a
per-structure domain with 64 two-slot thread records, and tagged variants use
a packed 64-bit address/tag word because 128-bit atomics are not lock-free on
this host.

## Atomics and platform notes

The verified host reports 8-byte atomics as lock-free and 16-byte atomics as
**not** lock-free, with and without `-mcx16`. Tagged-pointer code therefore
uses a packed 64-bit pointer/tag representation, and any 128-bit path must
return `LF_UNSUPPORTED` rather than silently using a library lock.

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
