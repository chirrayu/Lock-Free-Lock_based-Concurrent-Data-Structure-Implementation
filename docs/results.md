# Windows/MSYS2 pilot results

All numbers in this document were produced by `analysis/analyze.py` from CSV
files written by `build/lf_benchmark`. The script validated the complete
executed matrix before generating this report. No placeholder measurements were
used. These are **Windows/MSYS2 host results**, not Linux benchmark results.

## Measured configuration

| Item | Value |
|---|---|
| Platform | Windows-MSYS2 |
| Compiler | GCC 16.2.0 |
| Logical CPUs | 18 |
| Cache line | 64 bytes |
| 128-bit atomics lock-free | 0 |
| Operations per thread | 1,000,000 |
| Initial values | 1,024 |
| Seed | 12345 |
| Warmups recorded per measured row | 0 |
| Repetitions per configuration | 10 |
| Pilot rows validated | 720 |
| Thread counts | 1, 2, 4, 8 |
| Implementations | ms-hp, mutex-queue, tagged-ms-hp, treiber-hp, ttas-backoff-queue, two-lock-queue |
| Pinning in pilot matrix | none |

Warmups are executed once before a measured series when `--warmups` is set;
measured rows therefore record `warmup=0`. The shipped Windows scripts use zero
warmups. Latency percentiles are estimated from a 64-bucket logarithmic
histogram with linear interpolation inside a bucket. They are bounded-memory
estimates, not exact order statistics. Windows CPU time has coarse granularity;
`cpu_utilization` is written as `N/A` when the counter quantization makes a
value physically impossible. CAS counts, cache-miss counters, and Linux
context-switch data are `N/A` here.

## Summary table

| implementation | threads | workload | repetitions | throughput_mean_ops_s | throughput_std_ops_s | latency_p50_mean_ns | latency_p99_mean_ns | cpu_util_mean | peak_rss_mean_kb |
|---|---|---|---|---|---|---|---|---|---|
| mutex-queue | 1 | balanced | 10 | 11969382.78 | 587392.38 | 34.98 | 126.93 | 0.93 | 4815.60 |
| ttas-backoff-queue | 1 | balanced | 10 | 9297344.80 | 1126129.28 | 78.14 | 128.12 | 0.96 | 4869.20 |
| two-lock-queue | 1 | balanced | 10 | 8010628.17 | 311636.33 | 86.67 | 127.77 | 0.94 | 4878.40 |
| tagged-ms-hp | 1 | balanced | 10 | 7913529.19 | 809726.51 | 88.99 | 150.59 | 0.94 | 4875.60 |
| ms-hp | 1 | balanced | 10 | 7021098.22 | 570667.52 | 90.33 | 162.95 | 0.97 | 4893.60 |
| treiber-hp | 1 | balanced | 10 | 6669463.51 | 899728.08 | 89.76 | 198.86 | 0.95 | 4839.20 |
| ttas-backoff-queue | 2 | balanced | 10 | 7312681.90 | 185732.69 | 198.79 | 900.74 | 0.98 | 4902.40 |
| tagged-ms-hp | 2 | balanced | 10 | 7257264.47 | 691183.13 | 195.81 | 553.13 | 0.94 | 4907.20 |
| ms-hp | 2 | balanced | 10 | 6786079.60 | 605078.85 | 207.45 | 594.53 | 0.97 | 4910.80 |
| treiber-hp | 2 | balanced | 10 | 6708929.88 | 410205.99 | 163.17 | 968.16 | 0.97 | 4946.40 |
| mutex-queue | 2 | balanced | 10 | 6685903.90 | 1848822.32 | 144.78 | 985.22 | 0.96 | 4896.80 |
| two-lock-queue | 2 | balanced | 10 | 6317810.18 | 781885.87 | 187.00 | 1000.01 | 0.94 | 4919.20 |
| ms-hp | 4 | balanced | 10 | 6636967.56 | 478738.63 | 399.69 | 2247.65 | 0.90 | 5059.60 |
| ttas-backoff-queue | 4 | balanced | 10 | 6289793.06 | 789988.00 | 311.01 | 8155.80 | 0.98 | 5027.20 |
| treiber-hp | 4 | balanced | 10 | 6113887.59 | 1287341.97 | 386.27 | 4093.08 | 0.98 | 5007.60 |
| tagged-ms-hp | 4 | balanced | 10 | 4967667.16 | 398361.27 | 502.06 | 3516.65 | 0.91 | 5046.80 |
| two-lock-queue | 4 | balanced | 10 | 3457407.51 | 1013343.00 | 369.77 | 19921.69 | 0.74 | 5033.60 |
| mutex-queue | 4 | balanced | 10 | 3444615.39 | 333676.97 | 117.84 | 26178.09 | 0.48 | 5041.20 |
| ttas-backoff-queue | 8 | balanced | 10 | 4796047.12 | 217891.02 | 427.34 | 29034.76 | 0.98 | 5080.40 |
| treiber-hp | 8 | balanced | 10 | 3979942.85 | 241358.37 | 873.92 | 14893.75 | 0.94 | 5130.80 |
| ms-hp | 8 | balanced | 10 | 3164994.39 | 612229.18 | 1408.28 | 16366.86 | 0.86 | 5362.40 |
| two-lock-queue | 8 | balanced | 10 | 2878569.43 | 152746.30 | 468.10 | 36467.60 | 0.60 | 5105.20 |
| tagged-ms-hp | 8 | balanced | 10 | 2368016.58 | 134208.91 | 1883.99 | 20380.56 | 0.88 | 5190.40 |
| mutex-queue | 8 | balanced | 10 | 2018663.48 | 123851.12 | 458.22 | 47145.62 | 0.53 | 5086.40 |
| ttas-backoff-queue | 1 | consumer-heavy | 10 | 12876071.09 | 760232.88 | 1.82 | 126.68 | 0.90 | 4794.80 |
| mutex-queue | 1 | consumer-heavy | 10 | 12627618.31 | 1131401.36 | 21.95 | 126.78 | 0.95 | 4790.80 |
| tagged-ms-hp | 1 | consumer-heavy | 10 | 10857642.88 | 190862.44 | 71.92 | 127.17 | 0.91 | 4798.80 |
| treiber-hp | 1 | consumer-heavy | 10 | 10590546.01 | 641443.08 | 62.20 | 127.13 | 0.93 | 4794.80 |
| two-lock-queue | 1 | consumer-heavy | 10 | 9387881.39 | 181808.20 | 80.97 | 127.21 | 0.89 | 4786.80 |
| ms-hp | 1 | consumer-heavy | 10 | 9256681.41 | 191492.19 | 78.93 | 127.39 | 0.91 | 4798.80 |
| ms-hp | 2 | consumer-heavy | 10 | 11735208.24 | 1210724.50 | 106.63 | 501.19 | 0.95 | 4833.20 |
| treiber-hp | 2 | consumer-heavy | 10 | 8276998.49 | 202996.60 | 117.51 | 802.74 | 0.96 | 4833.60 |
| ttas-backoff-queue | 2 | consumer-heavy | 10 | 8257162.05 | 247450.16 | 146.13 | 859.20 | 0.97 | 4820.80 |
| two-lock-queue | 2 | consumer-heavy | 10 | 6699666.27 | 355524.44 | 123.39 | 1111.30 | 0.88 | 4828.40 |
| mutex-queue | 2 | consumer-heavy | 10 | 6486103.17 | 1752847.78 | 119.89 | 1147.15 | 0.95 | 4818.40 |
| tagged-ms-hp | 2 | consumer-heavy | 10 | 6139020.01 | 1714321.09 | 227.04 | 943.42 | 0.96 | 4841.60 |
| ms-hp | 4 | consumer-heavy | 10 | 8745552.48 | 740758.61 | 290.41 | 1780.50 | 0.89 | 4889.60 |
| treiber-hp | 4 | consumer-heavy | 10 | 7892189.00 | 1116064.11 | 306.43 | 2548.17 | 0.97 | 4879.60 |
| ttas-backoff-queue | 4 | consumer-heavy | 10 | 7182344.66 | 1042410.98 | 254.43 | 7371.06 | 0.99 | 4861.60 |
| tagged-ms-hp | 4 | consumer-heavy | 10 | 5397216.83 | 479415.70 | 519.46 | 2845.21 | 0.96 | 4884.80 |
| two-lock-queue | 4 | consumer-heavy | 10 | 3979051.88 | 204839.55 | 139.71 | 21017.18 | 0.63 | 4872.00 |
| mutex-queue | 4 | consumer-heavy | 10 | 3847621.34 | 341989.78 | 102.60 | 32675.81 | 0.44 | 4881.20 |
| ttas-backoff-queue | 8 | consumer-heavy | 10 | 7693021.48 | 501893.80 | 253.26 | 19992.28 | 0.96 | 4983.20 |
| tagged-ms-hp | 8 | consumer-heavy | 10 | 5561292.37 | 1117858.17 | 1026.78 | 7643.87 | 0.95 | 5014.00 |
| treiber-hp | 8 | consumer-heavy | 10 | 5208183.74 | 440418.70 | 884.64 | 8038.31 | 0.96 | 4946.40 |
| ms-hp | 8 | consumer-heavy | 10 | 5176152.11 | 334401.78 | 924.04 | 7488.80 | 0.90 | 5009.20 |
| two-lock-queue | 8 | consumer-heavy | 10 | 2303638.39 | 100663.67 | 369.13 | 53689.12 | 0.55 | 4948.80 |
| mutex-queue | 8 | consumer-heavy | 10 | 2231176.88 | 113037.06 | 273.04 | 48352.44 | 0.53 | 4952.80 |
| mutex-queue | 1 | producer-heavy | 10 | 10032039.53 | 672713.03 | 74.35 | 128.74 | 0.93 | 20740.00 |
| ttas-backoff-queue | 1 | producer-heavy | 10 | 9619235.85 | 209441.36 | 71.34 | 128.00 | 0.89 | 20736.00 |
| treiber-hp | 1 | producer-heavy | 10 | 8511758.65 | 203666.68 | 72.37 | 127.60 | 0.94 | 20707.60 |
| tagged-ms-hp | 1 | producer-heavy | 10 | 8462694.29 | 177612.74 | 86.03 | 134.46 | 0.93 | 20707.60 |
| ms-hp | 1 | producer-heavy | 10 | 7622590.53 | 150363.66 | 89.16 | 145.82 | 0.95 | 20715.20 |
| two-lock-queue | 1 | producer-heavy | 10 | 7445639.11 | 228891.99 | 88.15 | 190.79 | 0.94 | 20748.00 |
| treiber-hp | 2 | producer-heavy | 10 | 8540056.98 | 894651.31 | 111.53 | 908.06 | 0.96 | 36626.80 |
| ms-hp | 2 | producer-heavy | 10 | 7700717.30 | 4327380.66 | 238.70 | 788.19 | 0.97 | 36774.80 |
| ttas-backoff-queue | 2 | producer-heavy | 10 | 7635426.89 | 327607.95 | 172.30 | 895.48 | 0.98 | 36667.20 |
| mutex-queue | 2 | producer-heavy | 10 | 6220442.50 | 1600281.50 | 143.07 | 943.04 | 0.96 | 36726.40 |
| two-lock-queue | 2 | producer-heavy | 10 | 6047577.47 | 490256.73 | 135.52 | 1222.41 | 0.94 | 36647.60 |
| tagged-ms-hp | 2 | producer-heavy | 10 | 5527622.98 | 1421274.86 | 269.76 | 935.05 | 0.96 | 36750.00 |
| treiber-hp | 4 | producer-heavy | 10 | 7262449.81 | 1490654.27 | 271.61 | 4387.28 | 0.98 | 68344.80 |
| ttas-backoff-queue | 4 | producer-heavy | 10 | 6591118.37 | 559764.91 | 305.16 | 7144.17 | 0.97 | 68640.00 |
| ms-hp | 4 | producer-heavy | 10 | 6086638.76 | 603793.37 | 446.49 | 2591.99 | 0.94 | 68706.00 |
| two-lock-queue | 4 | producer-heavy | 10 | 3792767.12 | 424050.36 | 203.75 | 18959.84 | 0.65 | 68512.40 |
| tagged-ms-hp | 4 | producer-heavy | 10 | 3530378.00 | 389684.56 | 883.36 | 4045.40 | 0.98 | 68826.40 |
| mutex-queue | 4 | producer-heavy | 10 | 3200289.43 | 532688.05 | 122.98 | 28990.18 | 0.45 | 68541.20 |
| ttas-backoff-queue | 8 | producer-heavy | 10 | 5381436.87 | 789045.61 | 372.18 | 26631.16 | 0.97 | 132437.20 |
| treiber-hp | 8 | producer-heavy | 10 | 3893777.47 | 472164.13 | 759.63 | 21458.76 | 0.94 | 131722.00 |
| ms-hp | 8 | producer-heavy | 10 | 2965188.52 | 196886.74 | 1620.89 | 15038.23 | 0.91 | 133038.00 |
| tagged-ms-hp | 8 | producer-heavy | 10 | 2940014.29 | 1039255.49 | 1844.66 | 19679.73 | 0.93 | 133132.80 |
| two-lock-queue | 8 | producer-heavy | 10 | 2135875.85 | 94122.72 | 479.60 | 53642.04 | 0.57 | 132066.80 |
| mutex-queue | 8 | producer-heavy | 10 | 1870850.62 | 97649.77 | 452.76 | 51484.82 | 0.53 | 131934.80 |

## Observations from this dataset

- Highest mean balanced throughput in this dataset: **mutex-queue** with 1 thread at 11,969,383 ops/s.
- Lowest mean balanced p99 latency in this dataset: **mutex-queue** with 1 thread at 126.9 ns.
- Largest mean peak RSS in this dataset: **tagged-ms-hp** with 8 threads under producer-heavy at 133,133 KiB. Producer-heavy runs retain more inserted nodes until destruction, so higher memory use there is expected and is not by itself a leak diagnosis.
- These are descriptive observations from one Windows/MSYS2 host with unpinned heterogeneous logical CPUs; they are not general performance conclusions.

## Pinning probe

| implementation | pin_mode | repetitions | throughput_mean |
|---|---|---|---|
| ms-hp | none | 3 | 2989615.41 |
| ms-hp | sequential | 3 | 3866520.72 |
| ms-hp | spread | 3 | 3291956.43 |
| mutex-queue | none | 3 | 1588170.90 |
| mutex-queue | sequential | 3 | 2068966.51 |
| mutex-queue | spread | 3 | 1955219.73 |
| two-lock-queue | none | 3 | 2239545.98 |
| two-lock-queue | sequential | 3 | 3055236.59 |
| two-lock-queue | spread | 3 | 2950012.25 |

Pin modes were **requested** and recorded in the CSV. Achieved affinity was not recorded, so no claim about actual CPU placement is made. This host has heterogeneous logical CPUs.

## Figures

- `results/figures/throughput_vs_threads.png`
- `results/figures/latency_p99_vs_threads.png`
- `results/figures/throughput_by_workload.png`
- `results/figures/pin_probe.png`

## Reproduce

```sh
make clean
make
make test
make benchmark
bash benchmarks/run_windows_pilot.sh
bash benchmarks/run_pin_probe.sh
make analyze
```

The research target remains Linux x86-64. A Linux host must provide its own
hardware record, pinning policy, `perf` counters, ThreadSanitizer run, and full
repetition experiment before any cross-platform performance conclusion is
published.
