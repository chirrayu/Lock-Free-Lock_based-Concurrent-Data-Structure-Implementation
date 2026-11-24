# Verified development environment

Recorded 2026-11-23 from actual commands executed in this workspace. These are
observations, not assumptions or requirements.

## Host and toolchain

| Item | Observed value |
|---|---|
| Operating system | Microsoft Windows 11 Home Single Language, build `10.0.26300` |
| Processor | Intel(R) Core(TM) Ultra 5 125H |
| Physical cores | 14 |
| Logical processors | 18 |
| Shell | MSYS2 MinGW64 (`/mingw64/bin` on `PATH`) |
| Compiler | `gcc.exe (Rev7, Built by MSYS2 project) 16.2.0` |
| Make | GNU Make 4.4.1 |
| Python | 3.14.10 (MSYS2) |
| pandas / matplotlib | 3.1.1 / 3.11.2 |
| Git | Windows Git (`C:\Program Files\Git\cmd\git.exe`) |

The originally present `C:\MinGW` installation was unusable: GCC 6.3.0, no
linker (`ld`), no `pthread.h`, and no `make` on `PATH`. MSYS2 MinGW-w64 was
installed with `mingw-w64-x86_64-toolchain`, `make`,
`mingw-w64-x86_64-python`, `mingw-w64-x86_64-python-pandas`,
`mingw-w64-x86_64-python-matplotlib`, and `mingw-w64-x86_64-libatomic`.

## Concurrency capability probes (compiled and executed)

| Probe | Result |
|---|---|
| `pthread_barrier_init(..., 1)` | returned `0`; `pthread_barrier_wait` works |
| `clock_gettime(CLOCK_MONOTONIC, ...)` | works |
| `lf_logical_cpu_count()` | `18` |
| `lf_cache_line_size()` | `64` bytes |
| `__atomic_always_lock_free(8, 0)` | `1` (8-byte atomics are lock-free) |
| `__atomic_always_lock_free(16, 0)` | `0` |
| `lf_atomic_128_is_lock_free()` | `0` ("no"), with and without `-mcx16` |
| Link dependency for 16-byte atomics | requires `-latomic` after the object file |
| Windows peak-memory API | `GetProcessMemoryInfo` from `psapi.dll` is linked on MinGW builds |
| Benchmark math dependency | `-lm` is linked for the CPU-variance square root |
| Windows thread CPU clock | coarse/quantized: short runs can report `0`; longer probes advanced in 15.625 ms steps |

Consequence for design: 16-byte compare-and-swap must **not** be described as
lock-free on this host. The Phase 4 tagged-pointer implementation will use a
packed 64-bit pointer/tag representation and the 128-bit path will return
`LF_UNSUPPORTED` at runtime. The `-mcx16` flag does not change the observed
result here and is therefore not enabled by default.

## Platform limitations

- This is a Windows host. Linux-only facilities (`lscpu`, `perf` counters,
  `sched_setaffinity`) are unavailable, so those measurements will be recorded
  as `N/A` here rather than fabricated.
- ThreadSanitizer is not provided by this MSYS2 build; sanitizer runs require a
  native Linux toolchain and are documented as such.
- Any performance data gathered on this host must be labelled as
  **Windows/MSYS2 host results**. The research target remains Linux x86-64;
  final Linux experiments require a Linux machine and a fresh hardware record.

## Reproduction commands

From an MSYS2 MinGW64 shell:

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

Verified output:

```text
LF environment:
  compiler: GCC 16.2.0
  logical CPUs: 18
  cache line bytes: 64
  128-bit atomics lock-free: no
Phase 1 foundation checks: PASS
  workers=18 increments=18000 monotonic_ns=358414586400
```
