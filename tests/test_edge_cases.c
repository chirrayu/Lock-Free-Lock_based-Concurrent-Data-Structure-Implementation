#include "common.h"
#include "lock_based.h"
#include "lock_free.h"
#include "test_helpers.h"
#include "two_lock_queue.h"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHURN_THREADS 16U
#define CHURN_CYCLES 20U
#define OVERSUB_THREADS 32U
#define OVERSUB_OPS 200U
#define MIXED_OPS 100U
#define TAG_WRAP_OPS 200000U

typedef union {
    lf_queue_handle_t queue;
    lf_stack_t stack;
} edge_object_t;

typedef struct {
    const char *name;
    int is_queue;
    int tagged;
    lf_status_t (*init)(edge_object_t *object);
    lf_status_t (*insert)(edge_object_t *object, uintptr_t value);
    lf_status_t (*remove)(edge_object_t *object, uintptr_t *value);
    void (*destroy)(edge_object_t *object);
} edge_impl_t;

static lf_status_t queue_insert(edge_object_t *object, uintptr_t value) {
    return lf_queue_enqueue(&object->queue, value);
}

static lf_status_t queue_remove(edge_object_t *object, uintptr_t *value) {
    return lf_queue_dequeue(&object->queue, value);
}

static void queue_destroy(edge_object_t *object) {
    lf_queue_destroy(&object->queue);
}

static lf_status_t stack_insert(edge_object_t *object, uintptr_t value) {
    return lf_stack_push(&object->stack, value);
}

static lf_status_t stack_remove(edge_object_t *object, uintptr_t *value) {
    return lf_stack_pop(&object->stack, value);
}

static void stack_destroy(edge_object_t *object) {
    lf_stack_destroy(&object->stack);
}

#define DEFINE_QUEUE_INIT(name, constructor)                                  \
    static lf_status_t name(edge_object_t *object) {                          \
        return constructor(&object->queue);                                   \
    }

#define DEFINE_STACK_INIT(name, constructor)                                  \
    static lf_status_t name(edge_object_t *object) {                          \
        return constructor(&object->stack);                                   \
    }

DEFINE_QUEUE_INIT(init_mutex_queue, lf_mutex_queue_init)
DEFINE_STACK_INIT(init_mutex_stack, lf_mutex_stack_init)
DEFINE_QUEUE_INIT(init_ttas_queue, lf_ttas_queue_init)
DEFINE_STACK_INIT(init_ttas_stack, lf_ttas_stack_init)
DEFINE_QUEUE_INIT(init_ttas_backoff_queue, lf_ttas_backoff_queue_init)
DEFINE_STACK_INIT(init_ttas_backoff_stack, lf_ttas_backoff_stack_init)
DEFINE_QUEUE_INIT(init_two_lock_queue, lf_two_lock_queue_init)
DEFINE_STACK_INIT(init_treiber_deferred, lf_treiber_stack_init)
DEFINE_STACK_INIT(init_treiber_hp, lf_hp_treiber_stack_init)
DEFINE_STACK_INIT(init_tagged_treiber, lf_tagged_treiber_stack_init)
DEFINE_STACK_INIT(init_tagged_treiber_hp, lf_tagged_hp_treiber_stack_init)
DEFINE_QUEUE_INIT(init_ms_deferred, lf_ms_queue_init)
DEFINE_QUEUE_INIT(init_ms_hp, lf_hp_ms_queue_init)
DEFINE_QUEUE_INIT(init_tagged_ms, lf_tagged_ms_queue_init)
DEFINE_QUEUE_INIT(init_tagged_ms_hp, lf_tagged_hp_ms_queue_init)

static const edge_impl_t impls[] = {
    {"mutex-queue", 1, 0, init_mutex_queue, queue_insert, queue_remove,
     queue_destroy},
    {"mutex-stack", 0, 0, init_mutex_stack, stack_insert, stack_remove,
     stack_destroy},
    {"ttas-queue", 1, 0, init_ttas_queue, queue_insert, queue_remove,
     queue_destroy},
    {"ttas-stack", 0, 0, init_ttas_stack, stack_insert, stack_remove,
     stack_destroy},
    {"ttas-backoff-queue", 1, 0, init_ttas_backoff_queue, queue_insert,
     queue_remove, queue_destroy},
    {"ttas-backoff-stack", 0, 0, init_ttas_backoff_stack, stack_insert,
     stack_remove, stack_destroy},
    {"two-lock-queue", 1, 0, init_two_lock_queue, queue_insert, queue_remove,
     queue_destroy},
    {"treiber-deferred", 0, 0, init_treiber_deferred, stack_insert,
     stack_remove, stack_destroy},
    {"treiber-hp", 0, 0, init_treiber_hp, stack_insert, stack_remove,
     stack_destroy},
    {"tagged-treiber", 0, 1, init_tagged_treiber, stack_insert, stack_remove,
     stack_destroy},
    {"tagged-treiber-hp", 0, 1, init_tagged_treiber_hp, stack_insert,
     stack_remove, stack_destroy},
    {"ms-deferred", 1, 0, init_ms_deferred, queue_insert, queue_remove,
     queue_destroy},
    {"ms-hp", 1, 0, init_ms_hp, queue_insert, queue_remove, queue_destroy},
    {"tagged-ms", 1, 1, init_tagged_ms, queue_insert, queue_remove,
     queue_destroy},
    {"tagged-ms-hp", 1, 1, init_tagged_ms_hp, queue_insert, queue_remove,
     queue_destroy}
};

static int check(int condition, const char *impl, const char *case_name) {
    if (!condition) {
        (void)fprintf(stderr, "  %-22s %s: FAIL\n", impl, case_name);
        return -1;
    }
    return 0;
}

static int test_small_states(const edge_impl_t *impl) {
    edge_object_t object;
    uintptr_t value = UINTPTR_MAX;
    uintptr_t expected_first;
    uintptr_t expected_second;
    int result = 0;

    if (impl->init(&object) != LF_OK) {
        return check(0, impl->name, "init");
    }
    result |= check(impl->remove(&object, &value) == LF_EMPTY, impl->name,
                    "empty");
    result |= check(impl->remove(&object, NULL) == LF_INVALID, impl->name,
                    "null-output");

    expected_first = impl->is_queue ? 0U : UINTPTR_MAX;
    expected_second = impl->is_queue ? UINTPTR_MAX : 0U;
    result |= check(impl->insert(&object, 0U) == LF_OK, impl->name, "insert-0");
    result |= check(impl->insert(&object, UINTPTR_MAX) == LF_OK, impl->name,
                    "insert-max");
    result |= check(
        impl->remove(&object, &value) == LF_OK && value == expected_first,
        impl->name, "singleton-order-first");
    result |= check(
        impl->remove(&object, &value) == LF_OK && value == expected_second,
        impl->name, "singleton-order-second");
    result |= check(impl->remove(&object, &value) == LF_EMPTY, impl->name,
                    "drained");

    /* Destroying a structure that still owns nodes must still be safe. */
    result |= check(impl->insert(&object, 11U) == LF_OK, impl->name,
                    "residual-insert-a");
    result |= check(impl->insert(&object, 22U) == LF_OK, impl->name,
                    "residual-insert-b");
    impl->destroy(&object);
    return result;
}

static int test_null_handles(const edge_impl_t *impl) {
    if (impl->is_queue) {
        return check(lf_queue_enqueue(NULL, 1U) == LF_INVALID &&
                         lf_queue_dequeue(NULL, NULL) == LF_INVALID,
                     impl->name, "null-handle");
    }
    return check(lf_stack_push(NULL, 1U) == LF_INVALID &&
                     lf_stack_pop(NULL, NULL) == LF_INVALID,
                 impl->name, "null-handle");
}

static int test_churn(const edge_impl_t *impl) {
    unsigned cycle;

    for (cycle = 0U; cycle < 100U; ++cycle) {
        edge_object_t object;
        if (impl->init(&object) != LF_OK) {
            return check(0, impl->name, "churn-init");
        }
        if (impl->is_queue) {
            if (lf_test_queue_fifo(&object.queue, 4U) != 0) {
                impl->destroy(&object);
                return check(0, impl->name, "churn-fifo");
            }
        } else {
            if (lf_test_stack_lifo(&object.stack, 4U) != 0) {
                impl->destroy(&object);
                return check(0, impl->name, "churn-lifo");
            }
        }
        impl->destroy(&object);
    }
    return 0;
}

typedef struct {
    const edge_impl_t *impl;
    int failed;
} churn_worker_arg_t;

static void *churn_worker(void *raw_arg) {
    churn_worker_arg_t *arg = (churn_worker_arg_t *)raw_arg;
    unsigned cycle;

    for (cycle = 0U; cycle < CHURN_CYCLES; ++cycle) {
        edge_object_t object;
        unsigned i;

        lf_status_t status = arg->impl->init(&object);
        if (status != LF_OK) {
            (void)fprintf(stderr, "churn worker: init status %d\n",
                          (int)status);
            arg->failed = 1;
            return (void *)1;
        }
        for (i = 0U; i < 8U; ++i) {
            status = arg->impl->insert(&object, (uintptr_t)(i + 1U));
            if (status != LF_OK) {
                (void)fprintf(stderr, "churn worker: insert status %d\n",
                              (int)status);
                arg->failed = 1;
                break;
            }
        }
        for (i = 0U; i < 8U && !arg->failed; ++i) {
            uintptr_t value = 0U;
            status = arg->impl->remove(&object, &value);
            if (status != LF_OK) {
                (void)fprintf(stderr, "churn worker: remove status %d\n",
                              (int)status);
                arg->failed = 1;
                break;
            }
        }
        arg->impl->destroy(&object);
        if (arg->failed) {
            return (void *)1;
        }
    }
    return NULL;
}

static int test_concurrent_churn(const edge_impl_t *impl) {
    pthread_t threads[CHURN_THREADS];
    churn_worker_arg_t args[CHURN_THREADS];
    unsigned i;
    int ok = 1;

    memset(args, 0, sizeof(args));
    for (i = 0U; i < CHURN_THREADS; ++i) {
        args[i].impl = impl;
        if (pthread_create(&threads[i], NULL, churn_worker, &args[i]) != 0) {
            ok = 0;
            break;
        }
    }
    for (i = 0U; i < CHURN_THREADS && ok; ++i) {
        void *thread_result = NULL;
        if (pthread_join(threads[i], &thread_result) != 0 ||
            thread_result != NULL) {
            ok = 0;
        }
    }
    return check(ok, impl->name, "concurrent-churn");
}

static int test_oversubscribed(const edge_impl_t *impl) {
    edge_object_t object;
    int result = 0;

    if (impl->init(&object) != LF_OK) {
        return check(0, impl->name, "oversub-init");
    }
    if (impl->is_queue) {
        result |= check(lf_test_concurrent_queue(&object.queue, OVERSUB_THREADS,
                                                 OVERSUB_OPS) == 0,
                        impl->name, "oversub-queue");
        result |= check(lf_test_mixed_queue(&object.queue, OVERSUB_THREADS,
                                            MIXED_OPS) == 0,
                        impl->name, "oversub-mixed-queue");
    } else {
        result |= check(lf_test_concurrent_stack(&object.stack, OVERSUB_THREADS,
                                                 OVERSUB_OPS) == 0,
                        impl->name, "oversub-stack");
        result |= check(lf_test_mixed_stack(&object.stack, OVERSUB_THREADS,
                                            MIXED_OPS) == 0,
                        impl->name, "oversub-mixed-stack");
    }
    impl->destroy(&object);
    return result;
}

static int test_tag_wrap(const edge_impl_t *impl) {
    edge_object_t object;
    int result;

    if (impl->init(&object) != LF_OK) {
        return check(0, impl->name, "tag-wrap-init");
    }
    if (impl->is_queue) {
        result = lf_test_queue_fifo(&object.queue, TAG_WRAP_OPS);
    } else {
        result = lf_test_stack_lifo(&object.stack, TAG_WRAP_OPS);
    }
    impl->destroy(&object);
    return check(result == 0, impl->name, "tag-wrap-200k");
}

int main(void) {
    size_t i;
    unsigned passed = 0U;

    (void)printf("Edge-case suite:\n");
    for (i = 0U; i < sizeof(impls) / sizeof(impls[0]); ++i) {
        const edge_impl_t *impl = &impls[i];
        int ok = 0;

        ok |= test_small_states(impl);
        ok |= test_null_handles(impl);
        ok |= test_churn(impl);
        ok |= test_concurrent_churn(impl);
        ok |= test_oversubscribed(impl);
        if (impl->tagged) {
            ok |= test_tag_wrap(impl);
        }
        if (ok != 0) {
            return EXIT_FAILURE;
        }
        (void)printf("  %-22s PASS\n", impl->name);
        ++passed;
    }
    (void)printf("Edge-case suite: PASS (%u/%u configurations)\n", passed,
                 (unsigned)(sizeof(impls) / sizeof(impls[0])));
    return EXIT_SUCCESS;
}
