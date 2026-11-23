#include "benchmark_types.h"
#include "common.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ITERATIONS 1000U
#define MAX_WORKERS 64U

static _Atomic unsigned long shared_counter;
static pthread_barrier_t start_barrier;
static unsigned worker_results[MAX_WORKERS];

typedef struct {
    unsigned id;
} worker_arg_t;

static void *worker(void *arg) {
    const worker_arg_t *worker_arg = (const worker_arg_t *)arg;
    unsigned i;

    (void)pthread_barrier_wait(&start_barrier);
    for (i = 0; i < ITERATIONS; ++i) {
        atomic_fetch_add_explicit(&shared_counter, 1UL, memory_order_relaxed);
    }

    worker_results[worker_arg->id] = worker_arg->id + 1U;
    return lf_monotonic_ns() != 0U ? NULL : (void *)1;
}

int main(void) {
    pthread_t threads[MAX_WORKERS];
    worker_arg_t args[MAX_WORKERS];
    unsigned workers = lf_logical_cpu_count();
    void *thread_return;
    unsigned long expected;
    unsigned i;
    int rc;

    if (workers < 2U) {
        workers = 2U;
    }
    if (workers > MAX_WORKERS) {
        workers = MAX_WORKERS;
    }

    if (lf_status_name(LF_OK) == NULL ||
        lf_workload_name(LF_WORKLOAD_BALANCED) == NULL) {
        fprintf(stderr, "foundation: name helper validation failed\n");
        return EXIT_FAILURE;
    }
    if (lf_cache_line_size() == 0U || workers == 0U) {
        fprintf(stderr, "foundation: platform helper validation failed\n");
        return EXIT_FAILURE;
    }

    atomic_init(&shared_counter, 0UL);
    memset(worker_results, 0, sizeof(worker_results));
/* workers is capped at MAX_WORKERS, so the narrowing cast is safe. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-conversion"
    rc = pthread_barrier_init(&start_barrier, NULL, (int)workers);
#pragma GCC diagnostic pop
    if (rc != 0) {
        fprintf(stderr, "foundation: pthread_barrier_init failed (%d)\n", rc);
        return EXIT_FAILURE;
    }

    for (i = 0; i < workers; ++i) {
        args[i].id = i;
        rc = pthread_create(&threads[i], NULL, worker, &args[i]);
        if (rc != 0) {
            fprintf(stderr, "foundation: pthread_create failed (%d)\n", rc);
            return EXIT_FAILURE;
        }
    }

    for (i = 0; i < workers; ++i) {
        rc = pthread_join(threads[i], &thread_return);
        if (rc != 0 || thread_return != NULL) {
            fprintf(stderr, "foundation: worker %u failed\n", i);
            return EXIT_FAILURE;
        }
    }
    (void)pthread_barrier_destroy(&start_barrier);

    for (i = 0; i < workers; ++i) {
        if (worker_results[i] != i + 1U) {
            fprintf(stderr, "foundation: thread slot %u corrupt\n", i);
            return EXIT_FAILURE;
        }
    }

    expected = (unsigned long)workers * (unsigned long)ITERATIONS;
    if (atomic_load_explicit(&shared_counter, memory_order_relaxed) != expected) {
        fprintf(stderr, "foundation: lost atomic increments (got %lu, expected %lu)\n",
                atomic_load_explicit(&shared_counter, memory_order_relaxed), expected);
        return EXIT_FAILURE;
    }

    printf("Phase 1 foundation checks: PASS\n");
    printf("  workers=%u increments=%lu monotonic_ns=%llu\n", workers, expected,
           (unsigned long long)lf_monotonic_ns());
    return EXIT_SUCCESS;
}
