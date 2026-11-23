#include "lock_based.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define ORDER_COUNT 1024U
#define THREAD_COUNT 8
#define OPS_PER_THREAD 5000U
#define LOCK_ITERATIONS 20000U

static pthread_barrier_t phase_barrier;
static unsigned long long guarded_counter;

typedef struct {
    lf_lock_t *lock;
} lock_worker_arg_t;

typedef struct {
    void *structure;
    int is_queue;
    unsigned thread_id;
    unsigned total_values;
    atomic_uchar *seen;
} ds_worker_arg_t;

static void *lock_worker(void *arg) {
    lock_worker_arg_t *worker_arg = (lock_worker_arg_t *)arg;
    unsigned i;

    (void)pthread_barrier_wait(&phase_barrier);
    for (i = 0U; i < LOCK_ITERATIONS; ++i) {
        /* Deliberately non-atomic: the lock under test is the only guard. */
        lf_lock_acquire(worker_arg->lock);
        ++guarded_counter;
        lf_lock_release(worker_arg->lock);
    }
    return NULL;
}

static int test_lock_exclusion(lf_lock_kind_t kind) {
    lf_lock_t lock;
    pthread_t threads[THREAD_COUNT];
    lock_worker_arg_t args[THREAD_COUNT];
    void *thread_result;
    unsigned created = 0U;
    unsigned i;
    lf_status_t status = lf_lock_init(&lock, kind);

    if (status != LF_OK) {
        return -1;
    }
    guarded_counter = 0ULL;
    (void)pthread_barrier_init(&phase_barrier, NULL, THREAD_COUNT);

    for (i = 0U; i < THREAD_COUNT; ++i) {
        args[i].lock = &lock;
        if (pthread_create(&threads[i], NULL, lock_worker, &args[i]) != 0) {
            break;
        }
        ++created;
    }
    for (i = 0U; i < created; ++i) {
        if (pthread_join(threads[i], &thread_result) != 0 ||
            thread_result != NULL) {
            created = 0U;
            break;
        }
    }
    (void)pthread_barrier_destroy(&phase_barrier);
    lf_lock_destroy(&lock);

    if (created != THREAD_COUNT ||
        guarded_counter != (unsigned long long)THREAD_COUNT * LOCK_ITERATIONS) {
        return -1;
    }
    return 0;
}

static int test_queue_fifo(lf_queue_handle_t *queue) {
    uintptr_t i;
    uintptr_t value = 0U;

    for (i = 0U; i < ORDER_COUNT; ++i) {
        if (lf_queue_enqueue(queue, i) != LF_OK) {
            return -1;
        }
    }
    for (i = 0U; i < ORDER_COUNT; ++i) {
        if (lf_queue_dequeue(queue, &value) != LF_OK || value != i) {
            return -1;
        }
    }
    if (lf_queue_dequeue(queue, &value) != LF_EMPTY) {
        return -1;
    }
    if (lf_queue_dequeue(queue, NULL) != LF_INVALID) {
        return -1;
    }
    return 0;
}

static int test_stack_lifo(lf_stack_t *stack) {
    uintptr_t i;
    uintptr_t value = 0U;

    for (i = 0U; i < ORDER_COUNT; ++i) {
        if (lf_stack_push(stack, i) != LF_OK) {
            return -1;
        }
    }
    for (i = ORDER_COUNT; i > 0U; --i) {
        if (lf_stack_pop(stack, &value) != LF_OK || value != i - 1U) {
            return -1;
        }
    }
    if (lf_stack_pop(stack, &value) != LF_EMPTY) {
        return -1;
    }
    if (lf_stack_pop(stack, NULL) != LF_INVALID) {
        return -1;
    }
    return 0;
}

static void *push_worker(void *arg) {
    ds_worker_arg_t *worker_arg = (ds_worker_arg_t *)arg;
    unsigned base = worker_arg->thread_id * OPS_PER_THREAD + 1U;
    unsigned i;

    (void)pthread_barrier_wait(&phase_barrier);
    for (i = 0U; i < OPS_PER_THREAD; ++i) {
        uintptr_t value = (uintptr_t)(base + i);
        lf_status_t status = worker_arg->is_queue
            ? lf_queue_enqueue((lf_queue_handle_t *)worker_arg->structure, value)
            : lf_stack_push((lf_stack_t *)worker_arg->structure, value);
        if (status != LF_OK) {
            return (void *)1;
        }
    }
    return NULL;
}

static void *pop_worker(void *arg) {
    ds_worker_arg_t *worker_arg = (ds_worker_arg_t *)arg;

    (void)pthread_barrier_wait(&phase_barrier);
    for (;;) {
        uintptr_t value = 0U;
        lf_status_t status = worker_arg->is_queue
            ? lf_queue_dequeue((lf_queue_handle_t *)worker_arg->structure, &value)
            : lf_stack_pop((lf_stack_t *)worker_arg->structure, &value);

        if (status == LF_EMPTY) {
            return NULL;
        }
        if (status != LF_OK || value == 0U ||
            value > (uintptr_t)worker_arg->total_values) {
            return (void *)1;
        }
        if (atomic_exchange_explicit(&worker_arg->seen[value],
                                     (unsigned char)1,
                                     memory_order_relaxed) != (unsigned char)0) {
            return (void *)1; /* duplicate delivery */
        }
    }
}

static int run_ds_phase(void *(*entry)(void *), ds_worker_arg_t *args) {
    pthread_t threads[THREAD_COUNT];
    void *thread_result;
    unsigned created = 0U;
    unsigned i;
    int ok = 1;

    (void)pthread_barrier_init(&phase_barrier, NULL, THREAD_COUNT);
    for (i = 0U; i < THREAD_COUNT; ++i) {
        if (pthread_create(&threads[i], NULL, entry, &args[i]) != 0) {
            ok = 0;
            break;
        }
        ++created;
    }
    for (i = 0U; i < created; ++i) {
        if (pthread_join(threads[i], &thread_result) != 0 ||
            thread_result != NULL) {
            ok = 0;
        }
    }
    (void)pthread_barrier_destroy(&phase_barrier);
    return ok ? 0 : -1;
}

static int test_concurrent_ds(lf_queue_handle_t *queue, lf_stack_t *stack,
                              int is_queue) {
    unsigned total = THREAD_COUNT * OPS_PER_THREAD;
    atomic_uchar *seen = (atomic_uchar *)lf_calloc((size_t)total + 1U,
                                                   sizeof(*seen));
    ds_worker_arg_t args[THREAD_COUNT];
    unsigned i;
    int result = -1;

    if (seen == NULL) {
        return -1;
    }
    for (i = 0U; i <= total; ++i) {
        atomic_init(&seen[i], (unsigned char)0);
    }
    for (i = 0U; i < THREAD_COUNT; ++i) {
        args[i].structure = is_queue ? (void *)queue : (void *)stack;
        args[i].is_queue = is_queue;
        args[i].thread_id = i;
        args[i].total_values = total;
        args[i].seen = seen;
    }

    if (run_ds_phase(push_worker, args) != 0) {
        goto done;
    }
    if (run_ds_phase(pop_worker, args) != 0) {
        goto done;
    }
    result = 0;
    for (i = 1U; i <= total; ++i) {
        if (atomic_load_explicit(&seen[i], memory_order_relaxed) !=
            (unsigned char)1) {
            result = -1;
            break;
        }
    }

done:
    free(seen);
    return result;
}

int main(void) {
    static const lf_lock_kind_t kinds[] = {
        LF_LOCK_MUTEX, LF_LOCK_TTAS, LF_LOCK_TTAS_BACKOFF
    };
    unsigned passed = 0U;
    size_t index;

    for (index = 0U; index < sizeof(kinds) / sizeof(kinds[0]); ++index) {
        lf_queue_handle_t queue;
        lf_stack_t stack;
        int ok = 1;

        printf("  %-14s ", lf_lock_kind_name(kinds[index]));
        if (test_lock_exclusion(kinds[index]) != 0) {
            ok = 0;
        }
        if (lf_locked_queue_init(&queue, kinds[index]) != LF_OK) {
            ok = 0;
        } else {
            if (test_queue_fifo(&queue) != 0) {
                ok = 0;
            }
            if (test_concurrent_ds(&queue, NULL, 1) != 0) {
                ok = 0;
            }
            lf_queue_destroy(&queue);
        }
        if (lf_locked_stack_init(&stack, kinds[index]) != LF_OK) {
            ok = 0;
        } else {
            if (test_stack_lifo(&stack) != 0) {
                ok = 0;
            }
            if (test_concurrent_ds(NULL, &stack, 0) != 0) {
                ok = 0;
            }
            lf_stack_destroy(&stack);
        }

        printf("%s\n", ok ? "PASS" : "FAIL");
        if (ok) {
            ++passed;
        }
    }

    printf("Phase 2 lock-based checks: %s (%u/%u configurations)\n",
           passed == 3U ? "PASS" : "FAIL", passed, 3U);
    return passed == 3U ? EXIT_SUCCESS : EXIT_FAILURE;
}
