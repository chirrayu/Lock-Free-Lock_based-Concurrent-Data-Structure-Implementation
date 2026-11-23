#include "locks.h"

#include <stdatomic.h>
#include <stdlib.h>

#define LF_BACKOFF_MAX 64U

typedef struct {
    atomic_uint flag; /* 0 = free, 1 = held */
} lf_ttas_backoff_context_t;

static void backoff_pause(unsigned delay) {
    unsigned i;
    for (i = 0U; i < delay; ++i) {
        lf_cpu_relax();
    }
}

/*
 * TTAS with exponential backoff. Every failed observation or failed CAS
 * doubles the pause length up to LF_BACKOFF_MAX, reducing the number of
 * contenders hammering the same cache line. This improves aggregate progress
 * under high contention but is not fair: a late thread can be starved.
 */
static void ttas_backoff_acquire(void *context) {
    lf_ttas_backoff_context_t *lock_context =
        (lf_ttas_backoff_context_t *)context;
    unsigned delay = 1U;

    for (;;) {
        while (atomic_load_explicit(&lock_context->flag,
                                    memory_order_relaxed) != 0U) {
            backoff_pause(delay);
            if (delay < LF_BACKOFF_MAX) {
                delay <<= 1U;
            }
        }
        unsigned expected = 0U;
        if (atomic_compare_exchange_weak_explicit(
                &lock_context->flag, &expected, 1U,
                memory_order_acquire, memory_order_relaxed)) {
            return;
        }
        backoff_pause(delay);
        if (delay < LF_BACKOFF_MAX) {
            delay <<= 1U;
        }
    }
}

static void ttas_backoff_release(void *context) {
    atomic_store_explicit(&((lf_ttas_backoff_context_t *)context)->flag, 0U,
                          memory_order_release);
}

static void ttas_backoff_destroy(void *context) {
    free(context);
}

lf_status_t lf_ttas_backoff_lock_init(lf_lock_t *lock) {
    lf_ttas_backoff_context_t *lock_context;

    if (lock == NULL) {
        return LF_INVALID;
    }
    lock_context = (lf_ttas_backoff_context_t *)lf_malloc(sizeof(*lock_context));
    if (lock_context == NULL) {
        return LF_NOMEM;
    }
    atomic_init(&lock_context->flag, 0U);

    lock->context = lock_context;
    lock->acquire = ttas_backoff_acquire;
    lock->release = ttas_backoff_release;
    lock->destroy = ttas_backoff_destroy;
    return LF_OK;
}
