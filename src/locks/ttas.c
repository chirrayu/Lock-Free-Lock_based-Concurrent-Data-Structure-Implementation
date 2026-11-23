#include "locks.h"

#include <stdatomic.h>
#include <stdlib.h>

typedef struct {
    atomic_uint flag; /* 0 = free, 1 = held */
} lf_ttas_context_t;

/*
 * Test-and-Test-and-Set: spin on a cheap load while the flag is held, then
 * attempt the acquiring CAS. The acquire ordering publishes the previous
 * critical section; the release ordering in ttas_release publishes ours.
 */
static void ttas_acquire(void *context) {
    lf_ttas_context_t *ttas = (lf_ttas_context_t *)context;

    for (;;) {
        while (atomic_load_explicit(&ttas->flag, memory_order_relaxed) != 0U) {
            lf_cpu_relax();
        }
        unsigned expected = 0U;
        if (atomic_compare_exchange_weak_explicit(
                &ttas->flag, &expected, 1U,
                memory_order_acquire, memory_order_relaxed)) {
            return;
        }
    }
}

static void ttas_release(void *context) {
    atomic_store_explicit(&((lf_ttas_context_t *)context)->flag, 0U,
                          memory_order_release);
}

static void ttas_destroy(void *context) {
    free(context);
}

lf_status_t lf_ttas_lock_init(lf_lock_t *lock) {
    lf_ttas_context_t *ttas;

    if (lock == NULL) {
        return LF_INVALID;
    }
    ttas = (lf_ttas_context_t *)lf_malloc(sizeof(*ttas));
    if (ttas == NULL) {
        return LF_NOMEM;
    }
    atomic_init(&ttas->flag, 0U);

    lock->context = ttas;
    lock->acquire = ttas_acquire;
    lock->release = ttas_release;
    lock->destroy = ttas_destroy;
    return LF_OK;
}
