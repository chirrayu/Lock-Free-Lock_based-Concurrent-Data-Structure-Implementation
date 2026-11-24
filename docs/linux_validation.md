# Linux validation protocol

This document is a handoff protocol, not a result. None of the commands below
were executed on the Windows/MSYS2 development host, and no Linux measurement or
sanitizer outcome is claimed here.

## Prerequisites on the Linux x86-64 host

Record the following before running anything:

```sh
uname -a
lscpu
gcc --version
make --version
python --version
python -c "import pandas, matplotlib; print(pandas.__version__, matplotlib.__version__)"
perf --version
getconf _NPROCESSORS_ONLN
cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null || true
```

`perf stat` often requires elevated permissions or a kernel setting. Discover
available events instead of guessing counter names:

```sh
perf list | head -80
```

## Correctness and sanitizer

```sh
make clean
make
make info
make test
make stress
bash benchmarks/run_tsan_linux.sh
```

`run_tsan_linux.sh` refuses to run off Linux, probes GCC ThreadSanitizer
support, rebuilds with `-fsanitize=thread`, and runs the same correctness
suites. A result may be reported only if its exit status is zero.

## Controlled benchmark

`benchmarks/run_linux_full.sh` runs all 15 implementations with thread counts
1, 2, 4, 8, and 16 (skipping counts above the host), three workloads,
1,000,000 operations per thread, 1,024 initial values, seed 12345, 1 warmup,
10 repetitions, and requested `spread` pinning. Override variables are
documented in the script.

```sh
make benchmark
bash benchmarks/run_linux_full.sh
```

Each invocation writes one timing row to `results/raw/linux_full.csv`. When
`perf` is usable, each invocation also writes a separate counter log to
`results/raw/perf/`. `PERF_EVENTS` is configurable because available events are
CPU-specific; `PERF_EVENTS=none` skips counters. The main CSV retains `N/A` for
`cas_count` and `cache_miss_count` unless a Linux-specific merger is added, so
counter logs are never conflated with measured timing values.

## Analysis boundary

`analysis/analyze.py` is intentionally scoped to the validated Windows pilot
CSV files. It refuses incomplete matrices and writes `docs/results.md`. Do not
point it at `linux_full.csv` and call the output Windows results; extend the
validation constants and report wording for the Linux matrix first.

## Required evidence before a Linux performance claim

1. The hardware and toolchain records from the commands above.
2. A clean zero-warning build and passing correctness suites.
3. A zero-exit ThreadSanitizer run.
4. A complete 15 × thread-count × workload × 10 repetition matrix, validated
   for group counts, repetition indices, and metric sanity.
5. `perf` logs with event names and any permission caveats explicitly stated.
6. A separate results document labelled with the Linux host identity.

Until all six items exist, the only published performance observations are the
Windows/MSYS2 pilot results in [results.md](results.md).
