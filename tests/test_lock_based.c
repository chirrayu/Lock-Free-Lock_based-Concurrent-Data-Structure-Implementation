#include "lock_based.h"
#include "test_helpers.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#define THREAD_COUNT 8U
#define LOCK_ITERATIONS 20000U
#define ORDER_COUNT 1024U
#define OPS_PER_THREAD 5000U

static pthread_barrier_t lock_barrier;
static unsigned long long guarded_counter;

typedef struct {
    lf_lock_t *lock;
} lock_worker_arg_t;

static void *lock_worker(void *arg) {
    lock_worker_arg_t *worker_arg = (lock_worker_arg_t *)arg;
    unsigned i;

    (void)pthread_barrier_wait(&lock_barrier);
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
    (void)pthread_barrier_init(&lock_barrier, NULL, (int)THREAD_COUNT);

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
    (void)pthread_barrier_destroy(&lock_barrier);
    lf_lock_destroy(&lock);

    if (created != THREAD_COUNT ||
        guarded_counter != (unsigned long long)THREAD_COUNT * LOCK_ITERATIONS) {
        return -1;
    }
    return 0;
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
            ok &= lf_test_queue_fifo(&queue, ORDER_COUNT) == 0;
            ok &= lf_test_concurrent_queue(&queue, THREAD_COUNT,
                                           OPS_PER_THREAD) == 0;
            lf_queue_destroy(&queue);
        }
        if (lf_locked_stack_init(&stack, kinds[index]) != LF_OK) {
            ok = 0;
        } else {
            ok &= lf_test_stack_lifo(&stack, ORDER_COUNT) == 0;
            ok &= lf_test_concurrent_stack(&stack, THREAD_COUNT,
                                           OPS_PER_THREAD) == 0;
            lf_stack_destroy(&stack);
        }

        printf("%s\n", ok ? "PASS" : "FAIL");
        if (ok) {
            ++passed;
        }
    }

    printf("Phase 2 lock-based checks: %s (%u/%u configurations)\n",
           passed == 3U ? "PASS" : "FAIL", passed, 3U);
    printf("  threads=%u lock_iterations=%u ds_ops_per_thread=%u order_count=%u\n",
           THREAD_COUNT, LOCK_ITERATIONS, OPS_PER_THREAD, ORDER_COUNT);
    return passed == 3U ? EXIT_SUCCESS : EXIT_FAILURE;
}
