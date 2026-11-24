#include "test_helpers.h"

#include "common.h"
#include "locks.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define HELPER_MAX_THREADS 64U
#define HELPER_EMPTY_SPIN_LIMIT 50000000U

static pthread_barrier_t helper_barrier;

typedef struct {
    void *structure;
    int is_queue;
    unsigned thread_id;
    unsigned ops_per_thread;
    unsigned total_values;
    atomic_uchar *seen;
    atomic_uint *remaining;
} helper_worker_arg_t;

int lf_test_queue_fifo(lf_queue_handle_t *queue, unsigned count) {
    uintptr_t i;
    uintptr_t value = 0U;

    for (i = 0U; i < (uintptr_t)count; ++i) {
        if (lf_queue_enqueue(queue, i) != LF_OK) {
            return -1;
        }
    }
    for (i = 0U; i < (uintptr_t)count; ++i) {
        if (lf_queue_dequeue(queue, &value) != LF_OK || value != i) {
            return -1;
        }
    }
    if (lf_queue_dequeue(queue, &value) != LF_EMPTY) {
        return -1;
    }
    return lf_queue_dequeue(queue, NULL) == LF_INVALID ? 0 : -1;
}

int lf_test_stack_lifo(lf_stack_t *stack, unsigned count) {
    uintptr_t i;
    uintptr_t value = 0U;

    for (i = 0U; i < (uintptr_t)count; ++i) {
        if (lf_stack_push(stack, i) != LF_OK) {
            return -1;
        }
    }
    for (i = (uintptr_t)count; i > 0U; --i) {
        if (lf_stack_pop(stack, &value) != LF_OK || value != i - 1U) {
            return -1;
        }
    }
    if (lf_stack_pop(stack, &value) != LF_EMPTY) {
        return -1;
    }
    return lf_stack_pop(stack, NULL) == LF_INVALID ? 0 : -1;
}

static void *helper_push_worker(void *arg) {
    helper_worker_arg_t *worker_arg = (helper_worker_arg_t *)arg;
    unsigned base = worker_arg->thread_id * worker_arg->ops_per_thread + 1U;
    unsigned i;

    (void)pthread_barrier_wait(&helper_barrier);
    for (i = 0U; i < worker_arg->ops_per_thread; ++i) {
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

static void *helper_pop_worker(void *arg) {
    helper_worker_arg_t *worker_arg = (helper_worker_arg_t *)arg;

    (void)pthread_barrier_wait(&helper_barrier);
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
            return (void *)1;
        }
    }
}

static int helper_run_phase(void *(*entry)(void *), helper_worker_arg_t *args,
                            unsigned threads) {
    pthread_t thread_ids[HELPER_MAX_THREADS];
    void *thread_result;
    unsigned created = 0U;
    unsigned i;
    int ok = 1;

    if (threads > HELPER_MAX_THREADS) {
        return -1;
    }
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-conversion"
    (void)pthread_barrier_init(&helper_barrier, NULL, (int)threads);
#pragma GCC diagnostic pop
    for (i = 0U; i < threads; ++i) {
        if (pthread_create(&thread_ids[i], NULL, entry, &args[i]) != 0) {
            ok = 0;
            break;
        }
        ++created;
    }
    for (i = 0U; i < created; ++i) {
        if (pthread_join(thread_ids[i], &thread_result) != 0 ||
            thread_result != NULL) {
            ok = 0;
        }
    }
    (void)pthread_barrier_destroy(&helper_barrier);
    return ok ? 0 : -1;
}

static int helper_concurrent(void *structure, int is_queue, unsigned threads,
                             unsigned ops_per_thread) {
    unsigned total = threads * ops_per_thread;
    atomic_uchar *seen = (atomic_uchar *)lf_calloc((size_t)total + 1U,
                                                   sizeof(*seen));
    helper_worker_arg_t args[HELPER_MAX_THREADS];
    unsigned i;
    int result = -1;

    if (seen == NULL || threads > HELPER_MAX_THREADS) {
        free(seen);
        return -1;
    }
    for (i = 0U; i <= total; ++i) {
        atomic_init(&seen[i], (unsigned char)0);
    }
    for (i = 0U; i < threads; ++i) {
        args[i].structure = structure;
        args[i].is_queue = is_queue;
        args[i].thread_id = i;
        args[i].ops_per_thread = ops_per_thread;
        args[i].total_values = total;
        args[i].seen = seen;
    }

    if (helper_run_phase(helper_push_worker, args, threads) != 0) {
        goto done;
    }
    if (helper_run_phase(helper_pop_worker, args, threads) != 0) {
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

/*
 * Overlaps producers and consumers: every thread pushes its unique range,
 * then removes the same number of values. This exercises hazard publication
 * and retirement while nodes are still being allocated and linked.
 */
static void *helper_mixed_worker(void *arg) {
    helper_worker_arg_t *worker_arg = (helper_worker_arg_t *)arg;
    unsigned base = worker_arg->thread_id * worker_arg->ops_per_thread + 1U;
    unsigned i;

    (void)pthread_barrier_wait(&helper_barrier);
    for (i = 0U; i < worker_arg->ops_per_thread; ++i) {
        uintptr_t value = (uintptr_t)(base + i);
        lf_status_t status = worker_arg->is_queue
            ? lf_queue_enqueue((lf_queue_handle_t *)worker_arg->structure, value)
            : lf_stack_push((lf_stack_t *)worker_arg->structure, value);
        if (status != LF_OK) {
            (void)fprintf(stderr, "mixed worker: push status %d\n",
                          (int)status);
            return (void *)1;
        }
    }

    /*
     * Drain cooperatively. A fixed per-thread pop quota is unfair under
     * over-subscription: a descheduled thread can find the stack already
     * drained by faster threads and then spin forever. The shared counter
     * tracks removals still outstanding; any thread may remove any value.
     */
    for (;;) {
        uintptr_t value = 0U;
        lf_status_t status;
        unsigned spins = 0U;

        if (atomic_load_explicit(worker_arg->remaining, memory_order_acquire) ==
            0U) {
            break;
        }
        status = worker_arg->is_queue
            ? lf_queue_dequeue((lf_queue_handle_t *)worker_arg->structure,
                               &value)
            : lf_stack_pop((lf_stack_t *)worker_arg->structure, &value);
        if (status == LF_OK) {
            (void)atomic_fetch_sub_explicit(worker_arg->remaining, 1U,
                                            memory_order_acq_rel);
            if (value == 0U || value > (uintptr_t)worker_arg->total_values) {
                (void)fprintf(stderr,
                              "mixed worker: invalid value %llu\n",
                              (unsigned long long)value);
                return (void *)1;
            }
            if (atomic_exchange_explicit(&worker_arg->seen[value],
                                         (unsigned char)1,
                                         memory_order_relaxed) !=
                (unsigned char)0) {
                (void)fprintf(stderr,
                              "mixed worker: duplicate value %llu\n",
                              (unsigned long long)value);
                return (void *)1;
            }
            continue;
        }
        if (status != LF_EMPTY) {
            (void)fprintf(stderr, "mixed worker: unexpected status %d\n",
                          (int)status);
            return (void *)1;
        }
        if (atomic_load_explicit(worker_arg->remaining, memory_order_acquire) ==
            0U) {
            break;
        }
        lf_cpu_relax();
        if (++spins == HELPER_EMPTY_SPIN_LIMIT) {
            (void)fprintf(stderr, "mixed worker: empty spin timeout\n");
            return (void *)1;
        }
    }
    return NULL;
}

static int helper_mixed(void *structure, int is_queue, unsigned threads,
                        unsigned ops_per_thread) {
    unsigned total = threads * ops_per_thread;
    atomic_uchar *seen = (atomic_uchar *)lf_calloc((size_t)total + 1U,
                                                  sizeof(*seen));
    helper_worker_arg_t args[HELPER_MAX_THREADS];
    atomic_uint remaining;
    uintptr_t value = 0U;
    unsigned i;
    int result = -1;

    if (seen == NULL || threads > HELPER_MAX_THREADS) {
        free(seen);
        return -1;
    }
    for (i = 0U; i <= total; ++i) {
        atomic_init(&seen[i], (unsigned char)0);
    }
    atomic_init(&remaining, total);
    for (i = 0U; i < threads; ++i) {
        args[i].structure = structure;
        args[i].is_queue = is_queue;
        args[i].thread_id = i;
        args[i].ops_per_thread = ops_per_thread;
        args[i].total_values = total;
        args[i].seen = seen;
        args[i].remaining = &remaining;
    }

    if (helper_run_phase(helper_mixed_worker, args, threads) != 0) {
        goto done;
    }
    result = 0;
    for (i = 1U; i <= total; ++i) {
        if (atomic_load_explicit(&seen[i], memory_order_relaxed) !=
            (unsigned char)1) {
            (void)fprintf(stderr, "mixed helper: missing value %u\n", i);
            result = -1;
            break;
        }
    }
    if (result == 0 &&
        atomic_load_explicit(&remaining, memory_order_acquire) != 0U) {
        (void)fprintf(stderr, "mixed helper: remaining counter nonzero\n");
        result = -1;
    }
    if (result == 0) {
        lf_status_t status = is_queue
            ? lf_queue_dequeue((lf_queue_handle_t *)structure, &value)
            : lf_stack_pop((lf_stack_t *)structure, &value);
        if (status != LF_EMPTY) {
            (void)fprintf(stderr, "mixed helper: final status %d\n",
                          (int)status);
            result = -1;
        }
    }

done:
    free(seen);
    return result;
}

int lf_test_concurrent_queue(lf_queue_handle_t *queue, unsigned threads,
                             unsigned ops_per_thread) {
    return helper_concurrent(queue, 1, threads, ops_per_thread);
}

int lf_test_concurrent_stack(lf_stack_t *stack, unsigned threads,
                             unsigned ops_per_thread) {
    return helper_concurrent(stack, 0, threads, ops_per_thread);
}

int lf_test_mixed_queue(lf_queue_handle_t *queue, unsigned threads,
                        unsigned ops_per_thread) {
    return helper_mixed(queue, 1, threads, ops_per_thread);
}

int lf_test_mixed_stack(lf_stack_t *stack, unsigned threads,
                        unsigned ops_per_thread) {
    return helper_mixed(stack, 0, threads, ops_per_thread);
}
