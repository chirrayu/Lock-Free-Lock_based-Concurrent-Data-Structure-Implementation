#include "common.h"
#include "benchmark_types.h"

#include <errno.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

#ifdef _WIN32
static uint64_t qpc_ticks_to_ns(LARGE_INTEGER counter,
                                LARGE_INTEGER frequency) {
    uint64_t hz = (uint64_t)frequency.QuadPart;
    uint64_t ticks;
    uint64_t seconds;
    uint64_t remainder;

    if (hz == 0U) {
        return 0U;
    }
    ticks = (uint64_t)counter.QuadPart;
    seconds = ticks / hz;
    remainder = ticks % hz;
    return seconds * UINT64_C(1000000000) +
           (remainder * UINT64_C(1000000000)) / hz;
}
#endif

uint64_t lf_monotonic_ns(void) {
#ifdef _WIN32
    LARGE_INTEGER counter;
    LARGE_INTEGER frequency;
    if (!QueryPerformanceCounter(&counter) ||
        !QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) {
        return 0U;
    }
    return qpc_ticks_to_ns(counter, frequency);
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0;
    }
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) +
           (uint64_t)now.tv_nsec;
#endif
}

#ifdef _WIN32
static uint64_t filetime_to_ns(const FILETIME *value) {
    ULARGE_INTEGER wide;
    wide.LowPart = value->dwLowDateTime;
    wide.HighPart = value->dwHighDateTime;
    return (uint64_t)wide.QuadPart * UINT64_C(100);
}
#endif

uint64_t lf_thread_cpu_ns(void) {
#ifdef _WIN32
    FILETIME creation;
    FILETIME exit_time;
    FILETIME kernel;
    FILETIME user;

    if (!GetThreadTimes(GetCurrentThread(), &creation, &exit_time, &kernel,
                        &user)) {
        return 0U;
    }
    return filetime_to_ns(&kernel) + filetime_to_ns(&user);
#elif defined(__linux__)
    struct timespec now;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now) != 0) {
        return 0U;
    }
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) + (uint64_t)now.tv_nsec;
#else
    return 0U;
#endif
}

int lf_process_peak_rss_kb(uint64_t *peak_kb) {
    if (peak_kb == NULL) {
        return -1;
    }
#ifdef _WIN32
    {
        PROCESS_MEMORY_COUNTERS counters;
        if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters,
                                  sizeof(counters))) {
            return -1;
        }
        *peak_kb = (uint64_t)counters.PeakWorkingSetSize / UINT64_C(1024);
        return 0;
    }
#elif defined(__linux__)
    {
        FILE *status = fopen("/proc/self/status", "r");
        char line[256];

        if (status == NULL) {
            return -1;
        }
        while (fgets(line, sizeof(line), status) != NULL) {
            if (strncmp(line, "VmHWM:", 6) == 0) {
                unsigned long long value = 0ULL;
                if (sscanf(line + 6, "%llu", &value) == 1) {
                    *peak_kb = (uint64_t)value;
                    (void)fclose(status);
                    return 0;
                }
            }
        }
        (void)fclose(status);
        return -1;
    }
#else
    return -1;
#endif
}

int lf_process_context_switches(uint64_t *voluntary,
                                uint64_t *nonvoluntary) {
    if (voluntary == NULL || nonvoluntary == NULL) {
        return -1;
    }
#ifdef __linux__
    {
        FILE *status = fopen("/proc/self/status", "r");
        char line[256];
        int found = 0;

        if (status == NULL) {
            return -1;
        }
        while (fgets(line, sizeof(line), status) != NULL) {
            unsigned long long value = 0ULL;
            if (strncmp(line, "voluntary_ctxt_switches:", 24) == 0) {
                if (sscanf(line + 24, "%llu", &value) == 1) {
                    *voluntary = (uint64_t)value;
                    ++found;
                }
            } else if (strncmp(line, "nonvoluntary_ctxt_switches:", 27) == 0) {
                if (sscanf(line + 27, "%llu", &value) == 1) {
                    *nonvoluntary = (uint64_t)value;
                    ++found;
                }
            }
        }
        (void)fclose(status);
        return found == 2 ? 0 : -1;
    }
#else
    (void)voluntary;
    (void)nonvoluntary;
    return -1;
#endif
}

unsigned lf_logical_cpu_count(void) {
#ifdef _WIN32
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    return info.dwNumberOfProcessors > 0 ? (unsigned)info.dwNumberOfProcessors : 1U;
#elif defined(__linux__)
    long count = sysconf(_SC_NPROCESSORS_ONLN);
    return count > 0 && (unsigned long)count <= UINT_MAX ? (unsigned)count : 1U;
#else
    return 1U;
#endif
}

unsigned lf_cache_line_size(void) {
#if defined(__linux__) && defined(_SC_LEVEL1_DCACHE_LINESIZE)
    long value = sysconf(_SC_LEVEL1_DCACHE_LINESIZE);
    if (value > 0 && (unsigned long)value <= UINT_MAX) {
        return (unsigned)value;
    }
#endif
    return LF_CACHE_LINE_SIZE;
}

int lf_atomic_128_is_lock_free(void) {
#if defined(__SIZEOF_INT128__)
    __extension__ typedef __int128 lf_wide_int;
    _Atomic(lf_wide_int) value;
    atomic_init(&value, 0);
    return atomic_is_lock_free(&value) != 0;
#else
    return 0;
#endif
}

void *lf_malloc(size_t size) {
    return malloc(size);
}

void *lf_calloc(size_t count, size_t size) {
    return calloc(count, size);
}

char *lf_strdup(const char *value) {
    if (value == NULL) {
        return NULL;
    }
    size_t length = strlen(value) + 1U;
    char *copy = lf_malloc(length);
    if (copy != NULL) {
        memcpy(copy, value, length);
    }
    return copy;
}

const char *lf_status_name(lf_status_t status) {
    switch (status) {
    case LF_OK: return "ok";
    case LF_EMPTY: return "empty";
    case LF_NOMEM: return "out-of-memory";
    case LF_INVALID: return "invalid";
    case LF_UNSUPPORTED: return "unsupported";
    case LF_ERROR: return "error";
    default: return "unknown";
    }
}

const char *lf_workload_name(lf_workload_t workload) {
    switch (workload) {
    case LF_WORKLOAD_BALANCED: return "balanced";
    case LF_WORKLOAD_PRODUCER_HEAVY: return "producer-heavy";
    case LF_WORKLOAD_CONSUMER_HEAVY: return "consumer-heavy";
    default: return "unknown";
    }
}
