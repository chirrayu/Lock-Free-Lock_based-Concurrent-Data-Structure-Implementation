# Lock-Free vs. Lock-Based Concurrent Data Structures

OS-PRJ-08 is a C11 research project comparing lock-based and lock-free queues and
stacks under reproducible multi-threaded workloads.

## Status

- **Phase 1** — environment and architecture: complete and validated.
- **Phase 2** — lock-based implementations: complete and validated.
- **Phase 3** — fine-grained synchronization: complete and validated.
- **Phase 4** — lock-free structures and reclamation: complete and validated.
- **Phase 5** — benchmark harness, measured Windows/MSYS2 pilot, and validated
  analysis: complete.
- **Phase 6** — Linux validation protocol and final report: delivered; Linux
  execution is pending a documented Linux host.
- **Edge-case hardening** — dedicated 15-configuration edge suite and CLI/data
  validation tests: complete; two hazard-slot lifetime bugs found and fixed.

Implemented: mutex, TTAS and TTAS-with-exponential-backoff locks; a two-lock
Michael-Scott-style queue; and eight lock-free queue/stack variants using
deferred retirement, hazard pointers and packed 64-bit tagged pointers. `make
test` runs four correctness executables, including a mixed push/pop stress for
lock-free reclamation, plus a clearly labelled preliminary contention probe.

A C11 benchmark harness now records throughput, histogram-estimated latency
percentiles, CPU-time fairness, memory, and availability-flagged system metrics
for configurable implementations, thread counts, workloads, seeds, warmups,
repetitions, and pin modes. A validated 720-row Windows/MSYS2 pilot and 27-row
pinning probe are in `results/raw/`; the generated report is
[docs/results.md](docs/results.md). These are host-specific observations, not
Linux performance claims.

## Build and verify

On this host, builds must run inside the MSYS2 MinGW64 environment. From an
MSYS2 MinGW64 shell in the project directory:

```sh
make clean
make
make info
make test
make test-edge
make stress
make benchmark
bash benchmarks/run_windows_pilot.sh
bash benchmarks/run_pin_probe.sh
make analyze
```

From PowerShell:

```powershell
& C:\msys64\usr\bin\bash.exe -lc "export PATH=/mingw64/bin:/usr/bin:$PATH; cd '/c/Users/monik/Desktop/project/Lock-Free & Lock_based Concurrent Data Structure Implementation'; make clean; make; make info; make test"
```

`make test` runs the foundation test, the Phase 2 lock-based suite, the Phase 3
two-lock suite, and the Phase 4 lock-free suite. The lock-free suite checks
FIFO/LIFO ordering, no-loss/no-duplicate delivery, and overlapping mixed
push/pop workloads for all eight variants. `make test-edge` adds 15-configuration
edge coverage, benchmark CLI failure paths, and in-memory corruption checks for
the CSV validator; `make stress` runs both.

Observed Phase 2/3 output:

```text
  mutex          PASS
  ttas           PASS
  ttas-backoff   PASS
Phase 2 lock-based checks: PASS (3/3 configurations)
  threads=8 lock_iterations=20000 ds_ops_per_thread=5000 order_count=1024
Phase 3 two-lock queue correctness: PASS
  threads=8 ops_per_thread=5000 fill_count=1024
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
  threads=8 ops_per_thread=5000 mixed_threads=16 mixed_ops_per_thread=2000 order_count=1024
```

These are correctness results only. Hazard-pointer reclamation uses a
per-structure domain with 64 slots and two hazard pointers per slot. Slots are
leased for one operation and released on every exit path, so thread turnover
does not exhaust the domain. Tagged variants use a packed 64-bit address/tag
word because 128-bit atomics are not lock-free on this host.

The edge suite found two real lifetime bugs: permanently claimed hazard slots
exhausted the 64-slot domain across successive 32-thread phases, and a full
per-thread TLS cache returned an error instead of evicting a stale entry. Both
were fixed; the suite passes 15/15 configurations in 10/10 consecutive runs.
The benchmark CSV files were regenerated with the fixed binary.

## Atomics and platform notes

The verified host reports 8-byte atomics as lock-free and 16-byte atomics as
**not** lock-free, with and without `-mcx16`. Tagged-pointer code therefore
uses a packed 64-bit pointer/tag representation, and any 128-bit path must
return `LF_UNSUPPORTED` rather than silently using a library lock.

This host is Windows; Linux-only metrics (`perf` counters, `sched_setaffinity`)
will be recorded as `N/A` here. The research target remains Linux x86-64, and
final performance claims require experiments on a documented Linux machine.

## Phase 5 — benchmark and analysis

The executed pilot used 6 implementations, thread counts 1/2/4/8, three
workloads, 1,000,000 operations per thread, 1,024 initial values, seed 12345,
and 10 repetitions per configuration: 720 measured rows in total. A separate
27-row probe exercised requested pin modes `none`, `sequential`, and `spread`
with 8 threads.

Observed validation output:

```text
pilot_rows_validated=720
summary_rows=72
pin_rows_validated=27
```

Descriptive observations from that Windows/MSYS2 dataset:

```text
Highest mean balanced throughput: two-lock-queue, 1 thread, 9,264,627 ops/s
Lowest mean balanced p99 latency: two-lock-queue, 1 thread, 135.2 ns
Largest mean peak RSS: ms-hp, 8 threads, producer-heavy, 133,002 KiB
```

Latency percentiles are bounded-memory histogram estimates. `cpu_utilization`
is written as `N/A` when coarse Windows CPU-time quantization would make it
physically impossible. CAS counts, cache-miss counters, and Linux context
switches are `N/A` on this host. See [docs/methodology.md](docs/methodology.md)
for the full protocol and [docs/results.md](docs/results.md) for tables and
figures. `benchmarks/run_linux_full.sh` is an unexecuted template for the
Linux research target. The consolidated [final report](docs/final_report.md)
and [Linux validation protocol](docs/linux_validation.md) state exactly what is
and is not evidenced here.

## Edge-case coverage

`make test-edge` exercises all 15 implementations with empty/singleton states,
null handles, invalid output pointers, 100 sequential init/destroy cycles,
16-thread concurrent churn, 32-thread over-subscription, mixed push/pop draining,
and 200,000-operation tag-wrap probes for the packed tagged variants. It also
runs `tests/test_benchmark_cli.sh` (invalid CLI arguments, zero initial size,
warmups, no-header append) and `tests/test_analysis_validation.py` (in-memory
CSV corruption checks that never write fake data).

Observed output:

```text
Edge-case suite: PASS (15/15 configurations)
cli_csv_rows_validated=5
BENCHMARK_CLI_EDGE_PASS
ANALYSIS_EDGE_PASS
EDGE_REPEAT pass=10 fail=0
```

## Layout

```text
include/  public interfaces and shared types
src/      common utilities, locks, queues, stacks, memory, benchmark
tests/    correctness and stress executables
benchmarks/ experiment configurations
results/  raw data, processed tables, reports, graphs
analysis/ Pandas/Matplotlib processing
docs/     architecture, environment, algorithms, methodology, results, final report, Linux protocol
```

## Integrity policy

No placeholder benchmark results are generated. All reported values must come
from executed commands and recorded hardware/toolchain facts.
#   L o c k - F r e e - L o c k _ b a s e d - C o n c u r r e n t - D a t a - S t r u c t u r e - I m p l e m e n t a t i o n  
 