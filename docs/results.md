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
| two-lock-queue | 1 | balanced | 10 | 9264626.53 | 442185.27 | 81.04 | 135.25 | 0.96 | 4874.40 |
| ttas-backoff-queue | 1 | balanced | 10 | 7513482.91 | 1174183.18 | 86.78 | 147.37 | 0.95 | 4873.20 |
| mutex-queue | 1 | balanced | 10 | 7299839.94 | 754261.28 | 90.04 | 158.18 | 0.98 | 4812.80 |
| treiber-hp | 1 | balanced | 10 | 6636087.10 | 1073566.06 | 91.07 | 171.19 | 0.95 | 4846.80 |
| ms-hp | 1 | balanced | 10 | 6287839.57 | 529285.99 | 97.24 | 232.12 | 0.96 | 4881.60 |
| tagged-ms-hp | 1 | balanced | 10 | 5927247.43 | 641062.58 | 101.92 | 249.30 | 0.96 | 4867.60 |
| treiber-hp | 2 | balanced | 10 | 6503686.89 | 2070655.28 | 170.19 | 981.71 | 0.97 | 4882.80 |
| two-lock-queue | 2 | balanced | 10 | 6343263.22 | 1555140.91 | 179.76 | 1101.97 | 0.98 | 4902.40 |
| mutex-queue | 2 | balanced | 10 | 6174183.99 | 2770685.48 | 196.25 | 1505.62 | 0.95 | 4888.80 |
| ttas-backoff-queue | 2 | balanced | 10 | 6154204.50 | 320671.18 | 238.07 | 976.51 | 0.98 | 4903.20 |
| tagged-ms-hp | 2 | balanced | 10 | 5174728.82 | 2280325.30 | 354.57 | 1225.20 | 0.98 | 4913.60 |
| ms-hp | 2 | balanced | 10 | 4750082.18 | 1450034.11 | 327.42 | 1072.94 | 0.97 | 4906.40 |
| ttas-backoff-queue | 4 | balanced | 10 | 5504957.05 | 614524.66 | 345.47 | 10317.81 | 0.97 | 5064.80 |
| treiber-hp | 4 | balanced | 10 | 5269246.68 | 784658.55 | 452.67 | 3809.19 | 0.96 | 5002.00 |
| two-lock-queue | 4 | balanced | 10 | 4553632.50 | 443282.97 | 248.50 | 14139.18 | 0.74 | 5062.40 |
| ms-hp | 4 | balanced | 10 | 3856475.63 | 172594.20 | 781.59 | 3335.87 | 0.92 | 5073.60 |
| tagged-ms-hp | 4 | balanced | 10 | 3133547.31 | 506240.07 | 1041.07 | 3941.00 | 0.96 | 5055.60 |
| mutex-queue | 4 | balanced | 10 | 2500496.15 | 243844.74 | 203.86 | 32382.69 | 0.53 | 5062.80 |
| ttas-backoff-queue | 8 | balanced | 10 | 5958812.61 | 468003.00 | 343.15 | 24662.99 | 0.96 | 5161.20 |
| treiber-hp | 8 | balanced | 10 | 3689393.79 | 213790.59 | 1041.33 | 14781.73 | 0.93 | 5166.00 |
| two-lock-queue | 8 | balanced | 10 | 2653759.26 | 121633.81 | 481.60 | 40758.57 | 0.60 | 5239.60 |
| ms-hp | 8 | balanced | 10 | 2369268.34 | 162400.04 | 2315.48 | 14645.04 | 0.84 | 5297.20 |
| tagged-ms-hp | 8 | balanced | 10 | 2136089.30 | 145613.69 | 2451.94 | 18419.25 | 0.86 | 5312.00 |
| mutex-queue | 8 | balanced | 10 | 1256047.08 | 45463.67 | 707.50 | 67993.56 | 0.53 | 5111.60 |
| ttas-backoff-queue | 1 | consumer-heavy | 10 | 11021178.28 | 384883.06 | 54.28 | 126.88 | 0.96 | 4798.80 |
| two-lock-queue | 1 | consumer-heavy | 10 | 9818456.01 | 463223.42 | 78.30 | 127.11 | 0.94 | 4806.80 |
| treiber-hp | 1 | consumer-heavy | 10 | 8970894.16 | 352448.51 | 27.31 | 129.57 | 0.91 | 4794.80 |
| mutex-queue | 1 | consumer-heavy | 10 | 8674660.86 | 546843.09 | 83.35 | 127.39 | 0.97 | 4790.80 |
| ms-hp | 1 | consumer-heavy | 10 | 7963983.48 | 277425.79 | 90.01 | 158.44 | 0.96 | 4798.80 |
| tagged-ms-hp | 1 | consumer-heavy | 10 | 6968967.49 | 211857.82 | 94.44 | 236.45 | 0.96 | 4794.80 |
| ttas-backoff-queue | 2 | consumer-heavy | 10 | 7294583.14 | 944916.72 | 173.27 | 921.02 | 0.99 | 4830.80 |
| two-lock-queue | 2 | consumer-heavy | 10 | 6644121.18 | 443756.51 | 126.03 | 1007.38 | 0.96 | 4830.80 |
| ms-hp | 2 | consumer-heavy | 10 | 6442567.90 | 3355310.74 | 279.57 | 836.85 | 0.96 | 4830.40 |
| mutex-queue | 2 | consumer-heavy | 10 | 6184516.08 | 2740976.55 | 158.91 | 1631.53 | 0.96 | 4830.80 |
| tagged-ms-hp | 2 | consumer-heavy | 10 | 6166250.01 | 1680892.81 | 262.75 | 839.18 | 0.98 | 4849.60 |
| treiber-hp | 2 | consumer-heavy | 10 | 6080028.96 | 1489153.93 | 238.25 | 1067.95 | 0.97 | 4824.00 |
| ttas-backoff-queue | 4 | consumer-heavy | 10 | 9369700.47 | 721219.60 | 182.68 | 5754.43 | 0.98 | 4874.00 |
| treiber-hp | 4 | consumer-heavy | 10 | 5936984.29 | 1254879.39 | 505.69 | 2544.97 | 0.96 | 4898.80 |
| two-lock-queue | 4 | consumer-heavy | 10 | 4813111.18 | 458068.23 | 137.08 | 15318.70 | 0.63 | 4878.40 |
| tagged-ms-hp | 4 | consumer-heavy | 10 | 3807393.38 | 468780.62 | 776.73 | 3255.95 | 0.88 | 4899.20 |
| mutex-queue | 4 | consumer-heavy | 10 | 3126875.96 | 361878.34 | 112.00 | 33667.53 | 0.48 | 4886.00 |
| ms-hp | 4 | consumer-heavy | 10 | 3097981.99 | 207736.66 | 955.80 | 3804.99 | 0.93 | 4896.80 |
| ttas-backoff-queue | 8 | consumer-heavy | 10 | 6822418.47 | 409034.33 | 293.77 | 23823.72 | 0.98 | 5010.80 |
| treiber-hp | 8 | consumer-heavy | 10 | 4446538.45 | 362892.48 | 1284.00 | 7699.67 | 0.93 | 5000.80 |
| ms-hp | 8 | consumer-heavy | 10 | 3318680.11 | 164270.54 | 1806.46 | 7896.09 | 0.91 | 5044.80 |
| tagged-ms-hp | 8 | consumer-heavy | 10 | 2656099.25 | 164327.14 | 1773.25 | 10471.69 | 0.77 | 5018.00 |
| two-lock-queue | 8 | consumer-heavy | 10 | 2269145.63 | 110967.91 | 388.92 | 51948.33 | 0.56 | 4974.80 |
| mutex-queue | 8 | consumer-heavy | 10 | 1498965.68 | 69247.82 | 415.38 | 66196.32 | 0.50 | 4956.40 |
| ttas-backoff-queue | 1 | producer-heavy | 10 | 8790798.12 | 259333.29 | 59.33 | 140.63 | 0.97 | 20748.00 |
| two-lock-queue | 1 | producer-heavy | 10 | 8095848.33 | 398405.30 | 86.10 | 163.16 | 0.96 | 20745.20 |
| treiber-hp | 1 | producer-heavy | 10 | 7913770.13 | 458763.76 | 84.73 | 136.79 | 0.96 | 20696.00 |
| mutex-queue | 1 | producer-heavy | 10 | 7215649.01 | 448958.13 | 89.82 | 193.60 | 0.94 | 20740.00 |
| ms-hp | 1 | producer-heavy | 10 | 6600077.27 | 166251.65 | 95.71 | 224.22 | 0.93 | 20715.20 |
| tagged-ms-hp | 1 | producer-heavy | 10 | 5911792.58 | 113011.02 | 99.73 | 251.01 | 0.97 | 20699.20 |
| treiber-hp | 2 | producer-heavy | 10 | 7406155.51 | 3279615.88 | 149.67 | 1262.98 | 0.94 | 36557.20 |
| ttas-backoff-queue | 2 | producer-heavy | 10 | 7040396.61 | 2097817.58 | 203.05 | 889.05 | 0.99 | 36723.60 |
| two-lock-queue | 2 | producer-heavy | 10 | 6543435.02 | 2085673.86 | 156.71 | 1215.45 | 0.96 | 36750.00 |
| ms-hp | 2 | producer-heavy | 10 | 5945684.09 | 2545731.37 | 282.05 | 846.89 | 0.98 | 36664.00 |
| mutex-queue | 2 | producer-heavy | 10 | 5696387.96 | 2168106.33 | 169.62 | 1529.05 | 0.95 | 36725.60 |
| tagged-ms-hp | 2 | producer-heavy | 10 | 5644908.65 | 2356018.55 | 320.29 | 958.42 | 0.97 | 36738.00 |
| treiber-hp | 4 | producer-heavy | 10 | 6643092.16 | 876287.63 | 287.51 | 4167.53 | 0.96 | 68404.00 |
| ttas-backoff-queue | 4 | producer-heavy | 10 | 6613316.31 | 1317081.28 | 301.84 | 8651.84 | 0.97 | 68874.40 |
| two-lock-queue | 4 | producer-heavy | 10 | 3785657.61 | 299241.73 | 204.64 | 17201.27 | 0.66 | 68562.80 |
| tagged-ms-hp | 4 | producer-heavy | 10 | 3111080.94 | 407609.09 | 1026.65 | 3853.61 | 0.93 | 68944.40 |
| mutex-queue | 4 | producer-heavy | 10 | 2498712.22 | 182074.68 | 178.43 | 32428.81 | 0.53 | 68521.20 |
| ms-hp | 4 | producer-heavy | 10 | 2319673.26 | 516266.88 | 1268.25 | 4256.20 | 0.83 | 68841.20 |
| ttas-backoff-queue | 8 | producer-heavy | 10 | 4903355.45 | 726430.21 | 413.67 | 27996.59 | 0.95 | 132349.20 |
| treiber-hp | 8 | producer-heavy | 10 | 4012690.59 | 548787.87 | 694.90 | 18154.92 | 0.92 | 131828.40 |
| ms-hp | 8 | producer-heavy | 10 | 2303245.67 | 165938.71 | 2509.21 | 15613.47 | 0.93 | 133002.00 |
| two-lock-queue | 8 | producer-heavy | 10 | 2086171.54 | 161318.22 | 504.30 | 53715.63 | 0.57 | 132146.00 |
| tagged-ms-hp | 8 | producer-heavy | 10 | 1766232.63 | 88213.94 | 2708.25 | 25660.93 | 0.81 | 132954.40 |
| mutex-queue | 8 | producer-heavy | 10 | 1282657.81 | 40199.35 | 579.44 | 69641.00 | 0.51 | 131982.80 |

## Observations from this dataset

- Highest mean balanced throughput in this dataset: **two-lock-queue** with 1 thread at 9,264,627 ops/s.
- Lowest mean balanced p99 latency in this dataset: **two-lock-queue** with 1 thread at 135.2 ns.
- Largest mean peak RSS in this dataset: **ms-hp** with 8 threads under producer-heavy at 133,002 KiB. Producer-heavy runs retain more inserted nodes until destruction, so higher memory use there is expected and is not by itself a leak diagnosis.
- These are descriptive observations from one Windows/MSYS2 host with unpinned heterogeneous logical CPUs; they are not general performance conclusions.

## Pinning probe

| implementation | pin_mode | repetitions | throughput_mean |
|---|---|---|---|
| ms-hp | none | 3 | 1973947.58 |
| ms-hp | sequential | 3 | 2099738.06 |
| ms-hp | spread | 3 | 1942016.39 |
| mutex-queue | none | 3 | 1281161.81 |
| mutex-queue | sequential | 3 | 1223411.41 |
| mutex-queue | spread | 3 | 1303491.75 |
| two-lock-queue | none | 3 | 1904682.43 |
| two-lock-queue | sequential | 3 | 1943155.01 |
| two-lock-queue | spread | 3 | 1952411.17 |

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
