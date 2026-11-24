#ifndef LF_COMMON_H
#define LF_COMMON_H

#include <stddef.h>
#include <stdint.h>

#define LF_CACHE_LINE_SIZE 64U

typedef enum {
    LF_OK = 0,
    LF_EMPTY = 1,
    LF_NOMEM = -1,
    LF_INVALID = -2,
    LF_UNSUPPORTED = -3,
    LF_ERROR = -4
} lf_status_t;

uint64_t lf_monotonic_ns(void);
uint64_t lf_thread_cpu_ns(void);
int lf_process_peak_rss_kb(uint64_t *peak_kb);
int lf_process_context_switches(uint64_t *voluntary, uint64_t *nonvoluntary);
unsigned lf_logical_cpu_count(void);
unsigned lf_cache_line_size(void);
int lf_atomic_128_is_lock_free(void);

void *lf_malloc(size_t size);
void *lf_calloc(size_t count, size_t size);
char *lf_strdup(const char *value);

const char *lf_status_name(lf_status_t status);

#endif
