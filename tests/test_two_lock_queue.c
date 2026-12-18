#include "lock_based.h"
#include "test_helpers.h"
#include "two_lock_queue.h"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define FILL_COUNT 1024U
#define OPS_PER_THREAD 50000U
#define MAX_MEASURE_THREADS 16U
#define CORRECTNESS_THREADS 8U
#define CORRECTNESS_OPS_PER_THREAD 5000U

static pthread_barrier_t contention_barrier;

typedef struct {
    lf_queue_handle_t *queue;
    unsigned ops;
} contention_arg_t;

static void *contention_worker(void *arg) {
    contention_arg_t *worker_arg = (contention_arg_t *)arg;
    unsigned i;

    (void)pthread_barrier_wait(&contention_barrier);
    for (i = 0U; i < worker_arg->ops; ++i) {
        uintptr_t value = (uintptr_t)i + 1U;
        if (lf_queue_enqueue(worker_arg->queue, value) != LF_OK) {
            return (void *)1;
        }
        if (lf_queue_dequeue(worker_arg->queue, &value) != LF_OK) {
            return (void *)1;
        }
    }
    return NULL;
}

static int fill_queue(lf_queue_handle_t *queue) {
    unsigned i;
    for (i = 0U; i < FILL_COUNT; ++i) {
        if (lf_queue_enqueue(queue, (uintptr_t)i) != LF_OK) {
            return -1;
        }
    }
    return 0;
}

static void drain_queue(lf_queue_handle_t *queue) {
    uintptr_t value;
    while (lf_queue_dequeue(queue, &value) == LF_OK) {
        /* discard */
    }
}

static int measure(lf_queue_handle_t *queue, unsigned threads,
                   double *operations_per_second) {
    pthread_t thread_ids[MAX_MEASURE_THREADS];
    contention_arg_t args[MAX_MEASURE_THREADS];
    void *thread_result;
    uint64_t start;
    uint64_t end;
    unsigned created = 0U;
    unsigned i;
    int ok = 1;

    if (threads > MAX_MEASURE_THREADS) {
        return -1;
    }
    for (i = 0U; i < threads; ++i) {
        args[i].queue = queue;
        args[i].ops = OPS_PER_THREAD;
    }
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-conversion"
    (void)pthread_barrier_init(&contention_barrier, NULL, (int)threads);
#pragma GCC diagnostic pop

    start = lf_monotonic_ns();
    for (i = 0U; i < threads; ++i) {
        if (pthread_create(&thread_ids[i], NULL, contention_worker,
                           &args[i]) != 0) {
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
    end = lf_monotonic_ns();
    (void)pthread_barrier_destroy(&contention_barrier);

    if (!ok || end <= start) {
        return -1;
    }
    *operations_per_second = (double)((uint64_t)threads *
                                      (uint64_t)OPS_PER_THREAD * 2U) *
                             1000000000.0 / (double)(end - start);
    return 0;
}

int main(void) {
    static const unsigned thread_counts[] = {1U, 2U, 4U, 8U};
    lf_queue_handle_t two_lock;
    lf_status_t status;
    size_t index;
    int ok = 1;

    status = lf_two_lock_queue_init(&two_lock);
    if (status != LF_OK) {
        fprintf(stderr, "two-lock: init failed (%s)\n", lf_status_name(status));
        return EXIT_FAILURE;
    }
    ok &= lf_test_queue_fifo(&two_lock, FILL_COUNT) == 0;
    ok &= lf_test_concurrent_queue(&two_lock, CORRECTNESS_THREADS,
                                   CORRECTNESS_OPS_PER_THREAD) == 0;
    lf_queue_destroy(&two_lock);

    printf("Phase 3 two-lock queue correctness: %s\n", ok ? "PASS" : "FAIL");
    printf("  threads=%u ops_per_thread=%u fill_count=%u\n",
           CORRECTNESS_THREADS, CORRECTNESS_OPS_PER_THREAD, FILL_COUNT);
    if (!ok) {
        return EXIT_FAILURE;
    }

    printf("Preliminary contention probe (not benchmark data):\n");
    for (index = 0U; index < sizeof(thread_counts) / sizeof(thread_counts[0]);
         ++index) {
        lf_queue_handle_t single_lock;
        lf_queue_handle_t fine_grained;
        double single_rate = 0.0;
        double fine_rate = 0.0;

        if (lf_mutex_queue_init(&single_lock) != LF_OK ||
            lf_two_lock_queue_init(&fine_grained) != LF_OK) {
            fprintf(stderr, "two-lock: allocation failure in probe\n");
            return EXIT_FAILURE;
        }
        if (fill_queue(&single_lock) != 0 || fill_queue(&fine_grained) != 0 ||
            measure(&single_lock, thread_counts[index], &single_rate) != 0 ||
            measure(&fine_grained, thread_counts[index], &fine_rate) != 0) {
            fprintf(stderr, "two-lock: probe failed at %u threads\n",
                    thread_counts[index]);
            lf_queue_destroy(&single_lock);
            lf_queue_destroy(&fine_grained);
            return EXIT_FAILURE;
        }
        drain_queue(&single_lock);
        drain_queue(&fine_grained);
        lf_queue_destroy(&single_lock);
        lf_queue_destroy(&fine_grained);

        printf("  threads=%u mutex=%9.0f ops/s two-lock=%9.0f ops/s\n",
               thread_counts[index], single_rate, fine_rate);
    }
    return EXIT_SUCCESS;
}
