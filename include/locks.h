#ifndef LF_LOCKS_H
#define LF_LOCKS_H

#include "common.h"

#include <stdatomic.h>

/* Architecture hint that a spin loop is in progress. */
static inline void lf_cpu_relax(void) {
#if defined(__x86_64__) || defined(__i386__)
    __asm__ __volatile__("pause" ::: "memory");
#elif defined(__aarch64__) || defined(__arm__)
    __asm__ __volatile__("yield" ::: "memory");
#else
    atomic_signal_fence(memory_order_seq_cst);
#endif
}

typedef struct lf_lock {
    void *context;
    void (*acquire)(void *context);
    void (*release)(void *context);
    void (*destroy)(void *context);
} lf_lock_t;

typedef enum {
    LF_LOCK_MUTEX = 0,
    LF_LOCK_TTAS = 1,
    LF_LOCK_TTAS_BACKOFF = 2
} lf_lock_kind_t;

lf_status_t lf_lock_init(lf_lock_t *lock, lf_lock_kind_t kind);
void lf_lock_acquire(lf_lock_t *lock);
void lf_lock_release(lf_lock_t *lock);
void lf_lock_destroy(lf_lock_t *lock);
const char *lf_lock_kind_name(lf_lock_kind_t kind);

/* Concrete lock constructors used by the dispatch table. */
lf_status_t lf_mutex_lock_init(lf_lock_t *lock);
lf_status_t lf_ttas_lock_init(lf_lock_t *lock);
lf_status_t lf_ttas_backoff_lock_init(lf_lock_t *lock);

#endif
