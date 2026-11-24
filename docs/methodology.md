# Benchmark methodology

This document describes the executable experiment design. It does not contain
results; measured values are written by `analysis/analyze.py` into
[results.md](results.md) after real CSV data exists.

## Research target and host boundary

The research target is Linux x86-64 with `pthreads`, pinned CPUs, and `perf`
counters. The only verified host available while developing this phase is
Windows 11 / MSYS2 MinGW-w64. Every CSV row therefore carries a `platform`
column. Windows data is labelled `Windows-MSYS2` and must not be presented as
Linux evidence.

Linux-only fields (`perf` CAS/cache counters, native affinity in the Windows
runs, and Linux `/proc` context switches) are written as `N/A` when
unavailable. They are never simulated.

## Harness

`build/lf_benchmark` is a C11 executable with these configurable inputs:

| CLI option | Meaning |
|---|---|
| `--impl` | one implementation from `lf_benchmark --list` |
| `--threads` | worker threads, 1..64 |
| `--ops` | attempted operations per thread |
| `--initial` | values inserted before workers start |
| `--seed` | base PRNG seed; each thread derives an independent stream |
| `--warmups` | unmeasured runs before the first recorded run |
| `--reps` | measured repetitions written as separate CSV rows |
| `--workload` | `balanced`, `producer-heavy`, or `consumer-heavy` |
| `--pin` | `none`, `sequential`, or `spread` |
| `--out` | CSV destination |
| `--label` | experiment label stored in each row |
| `--header` / `--no-header` | write a fresh header or append rows only |

Every worker performs exactly `--ops` operations. A deterministic SplitMix64
stream selects insert versus remove. The three workloads use insert thresholds
of 50%, 75%, and 25%, respectively. Insert values are unique and disjoint from
the 1,024 preloaded values, so any successful remove can be checked for
integrity in principle; the benchmark's primary purpose is timing, not a
second correctness suite.

A successful operation and an `LF_EMPTY` remove are both valid measured
outcomes. Any other status aborts that repetition.

## Metrics

| CSV field | Source and interpretation |
|---|---|
| `throughput_ops_s` | `total_operations / elapsed_ns`; `elapsed_ns` is wall-clock span from earliest to latest worker |
| `latency_*_ns` | per-operation start/end wall-clock samples aggregated into 64 logarithmic buckets; percentiles are interpolated estimates, not exact order statistics |
| `cpu_ns`, `cpu_min_ns`, `cpu_max_ns`, `cpu_cv` | per-thread CPU time and its coefficient of variation, a fairness proxy; Windows CPU-time granularity is coarse |
| `cpu_utilization` | summed worker CPU time divided by wall-clock span times thread count |
| `empty_removes` | number of removes that observed an empty structure |
| `peak_rss_kb` | Windows peak working-set or Linux `VmHWM` in KiB; platform-specific memory proxy |
| `context_switches` | Linux `/proc/self/status` deltas; `N/A` on Windows |
| `cas_count`, `cache_miss_count` | `perf` counters; `N/A` until collected on Linux |
| `atomic128_lock_free` | runtime capability probe; `0` on the verified host |

## Windows pilot matrix

`benchmarks/run_windows_pilot.sh` executes a real exploratory matrix on the
verified host:

- 6 implementations: `mutex-queue`, `ttas-backoff-queue`, `two-lock-queue`,
  `treiber-hp`, `ms-hp`, `tagged-ms-hp`
- thread counts: 1, 2, 4, 8
- workloads: balanced, producer-heavy, consumer-heavy
- 1,000,000 operations per thread
- initial size 1,024
- seed 12,345
- 0 warmups and 10 measured repetitions
- pin mode `none` because the verified host has heterogeneous logical CPUs

This is 720 measured rows. The results are descriptive of one Windows/MSYS2
machine and are not a controlled Linux comparison.

`benchmarks/run_pin_probe.sh` separately exercises `none`, `sequential`, and
`spread` pin modes with 8 threads, 1,000,000 operations, 3 repetitions, and the
balanced workload. Its purpose is to prove that pinning is configurable and
executed, not to rank algorithms on heterogeneous CPUs.

## Linux research-target template

`benchmarks/run_linux_full.sh` is a template for a controlled Linux x86-64 host.
It was **not executed** on the Windows/MSYS2 development host. It refuses to run
under any other kernel, records CPU-governor and logical-CPU observations, runs
all 15 implementations with thread counts 1, 2, 4, 8, and 16 (skipping counts
above the host), three workloads, 1,000,000 operations per thread, 1 warmup,
and 10 repetitions. Pin mode defaults to `spread`.

When `perf` is available, each invocation writes a separate counter log under
`results/raw/perf/`. `PERF_EVENTS` is configurable because event names vary by
CPU; `PERF_EVENTS=none` skips counter collection. The main CSV keeps
`cas_count` and `cache_miss_count` as `N/A` unless a Linux-specific merger is
added, so counter logs remain distinct from timing data and are never guessed.

## Reproduction

From an MSYS2 MinGW64 shell:

```sh
make clean
make
make test
make test-edge
make benchmark
bash benchmarks/run_windows_pilot.sh
bash benchmarks/run_pin_probe.sh
make analyze
```

From PowerShell, wrap the commands with the verified Bash launcher described in
[README.md](../README.md).

## Analysis integrity

`analysis/analyze.py` refuses to run if the real CSV files are missing. It reads
only rows written by the harness, computes grouped summaries, writes
`results/tables/`, renders `results/figures/`, and regenerates
`docs/results.md`. It does not synthesize measurements or fill missing metrics.
