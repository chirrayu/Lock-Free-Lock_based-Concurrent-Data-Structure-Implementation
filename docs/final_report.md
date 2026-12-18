# Final research report

## Status and integrity statement

Phases 1–5 were implemented and validated on the verified Windows 11 / MSYS2
MinGW-w64 host. Correctness evidence and a real 720-row timing pilot are
available. The research target remains Linux x86-64; **no Linux benchmark or
sanitizer result is claimed** because no Linux host was available. The Linux
execution protocol is documented in [linux_validation.md](linux_validation.md)
and is ready to run on a documented machine.

All numbers below come from executed commands and CSV files written by
`build/lf_benchmark`. Missing platform-specific metrics are `N/A`.

## Research goal

Compare lock-based and lock-free concurrent queues and stacks under reproducible
multi-threaded workloads, focusing on throughput, latency, contention behaviour,
fairness, and memory use. The implementations share common queue/stack
adapters, so timing differences within a structure family come from the
synchronization strategy rather than from unrelated interface code.

## Implementations

| Family | Variants | Synchronization |
|---|---|---|
| Single-lock queue/stack | mutex, TTAS, TTAS-backoff | one `pthread_mutex_t` or spinlock per object |
| Fine-grained queue | two-lock Michael-Scott-style | separate head and tail locks |
| Treiber stack | deferred, hazard-pointer, tagged, tagged + hazard-pointer | CAS with optional reclamation and packed pointer/tag |
| Michael-Scott queue | deferred, hazard-pointer, tagged, tagged + hazard-pointer | CAS with optional reclamation and packed pointer/tag |

The verified host reports 8-byte atomics as lock-free and 16-byte atomics as
not lock-free. Tagged variants therefore use a packed 64-bit pointer/tag word;
no 128-bit CAS path is claimed to be lock-free.

## Correctness evidence

Verified with a clean build, zero warnings, and the full suite repeated 10
times:

```text
Phase 1 foundation checks: PASS
  workers=18 increments=18000 monotonic_ns=<host timestamp>
Phase 2 lock-based checks: PASS (3/3 configurations)
  threads=8 lock_iterations=20000 ds_ops_per_thread=5000 order_count=1024
Phase 3 two-lock queue correctness: PASS
  threads=8 ops_per_thread=5000 fill_count=1024
Phase 4 lock-free checks: PASS (8/8 configurations)
  threads=8 ops_per_thread=5000 mixed_threads=16 mixed_ops_per_thread=2000 order_count=1024
Edge-case suite: PASS (15/15 configurations)
REPEATED_SUITE_10_10_PASS
EDGE_REPEAT pass=10 fail=0
```

The suites cover FIFO/LIFO ordering, no-loss/no-duplicate concurrent delivery,
mutual exclusion, empty/invalid inputs, and overlapping mixed push/pop stress
for all eight lock-free variants. The edge suite adds empty/singleton states,
null handles, 100 sequential init/destroy cycles, 16-thread concurrent churn,
32-thread over-subscription, cooperative mixed draining, 200,000-operation
tag-wrap probes, benchmark CLI failure paths, and in-memory CSV validator
corruption checks.

Two real lifetime bugs were found by the edge suite and fixed before the final
measurements: hazard slots were originally claimed permanently and exhausted
the 64-slot domain across successive 32-thread phases; the per-thread TLS cache
also returned `LF_ERROR` instead of evicting a stale domain entry. Slots are now
leased per operation and released on every exit path, and the cache uses
round-robin eviction. The published CSV files were regenerated with the fixed
binary. ThreadSanitizer was not available on this MSYS2 build;
`benchmarks/run_tsan_linux.sh` is an unexecuted Linux template.

## Performance evidence: Windows/MSYS2 pilot

The validated matrix used 6 implementations, thread counts 1/2/4/8, three
workloads, 1,000,000 operations per thread, 1,024 initial values, seed 12345,
and 10 repetitions per configuration. Validation output:

```text
pilot_rows_validated=720
summary_rows=72
pin_rows_validated=27
```

Descriptive observations from [results.md](results.md):

| Observation | Value |
|---|---|
| Highest mean balanced throughput | `two-lock-queue`, 1 thread, 9,264,627 ops/s |
| Highest mean balanced throughput at 8 threads | `ttas-backoff-queue`, 5,958,813 ops/s |
| Lowest mean balanced p99 latency | `two-lock-queue`, 1 thread, 135.2 ns |
| Lowest mean balanced p99 latency at 8 threads | `ms-hp`, 14,645.0 ns |
| Largest mean peak RSS | `ms-hp`, 8 threads, producer-heavy, 133,002 KiB |

The producer-heavy workload intentionally retains inserted nodes until destroy,
so its larger memory footprint is expected and is not by itself a leak
diagnosis. Latency percentiles are histogram estimates, not exact order
statistics. Windows CPU time is quantized; impossible CPU-utilization values
are written as `N/A` rather than silently averaged.

A separate 27-row probe requested `none`, `sequential`, and `spread` pin modes
with 8 threads. The highest mean throughput varied by implementation:
`sequential` for `ms-hp`, and `spread` for both `mutex-queue` and
`two-lock-queue`. The host has heterogeneous logical CPUs and achieved affinity
was not recorded, so this is not a placement recommendation.

Figures:

- [throughput_vs_threads.png](../results/figures/throughput_vs_threads.png)
- [latency_p99_vs_threads.png](../results/figures/latency_p99_vs_threads.png)
- [throughput_by_workload.png](../results/figures/throughput_by_workload.png)
- [pin_probe.png](../results/figures/pin_probe.png)

## Metrics collected

| Metric | Status here |
|---|---|
| Throughput | Measured for every row |
| Latency p50/p90/p95/p99/p999 and min/max | Estimated from 64 logarithmic buckets |
| CPU time, min/max, coefficient of variation | Measured with coarse Windows thread clocks; fairness proxy |
| CPU utilization | Measured when physically plausible, otherwise `N/A` |
| Peak working set / RSS | Measured per repetition |
| Empty removes | Measured |
| Context switches | `N/A` on Windows; available from `/proc` on Linux |
| CAS count / cache misses | `N/A` until collected with Linux `perf` |
| Pinning | Requested modes executed; achieved affinity not recorded |

## Limitations

- One Windows host, unpinned heterogeneous logical processors, and no isolated
  CPU governor: cross-implementation ranking is descriptive only.
- Hazard-pointer domains use a fixed 64-record capacity, matching the harness
  thread limit.
- The 16-bit tag wraps and is not a permanent ABA proof.
- No Linux `perf`, `sched_setaffinity`, `lscpu`, or ThreadSanitizer evidence
  exists in this repository.
- `analysis/analyze.py` validates the Windows pilot schema specifically; a
  Linux report requires extending its constants and wording first.

## Reproduce

```sh
make clean
make
make info
make test
make stress
make benchmark
bash benchmarks/run_windows_pilot.sh
bash benchmarks/run_pin_probe.sh
make analyze
```

On a documented Linux host, follow [linux_validation.md](linux_validation.md)
before making any Linux performance claim.

## Conclusion

All structures compile cleanly and pass repeated correctness tests. The C11
harness reproduces the requested workload configuration and produces validated,
labelled Windows/MSYS2 performance data with honest `N/A` handling for
unavailable metrics. A final cross-platform performance conclusion is
intentionally withheld until the Linux protocol is executed and its evidence is
recorded.
