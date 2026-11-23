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
#elif defined(__linux__)
#include <unistd.h>
#endif

uint64_t lf_monotonic_ns(void) {
#ifdef _WIN32
    LARGE_INTEGER counter;
    LARGE_INTEGER frequency;
    if (!QueryPerformanceCounter(&counter) ||
        !QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) {
        return 0;
    }
    return ((uint64_t)counter.QuadPart * UINT64_C(1000000000)) /
           (uint64_t)frequency.QuadPart;
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0;
    }
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) +
           (uint64_t)now.tv_nsec;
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
