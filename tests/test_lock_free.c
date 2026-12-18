#include "common.h"
#include "lock_free.h"
#include "tagged.h"
#include "test_helpers.h"

#include <stdio.h>
#include <stdlib.h>

#define ORDER_COUNT 1024U
#define THREAD_COUNT 8U
#define OPS_PER_THREAD 5000U
#define MIXED_THREAD_COUNT 16U
#define MIXED_OPS_PER_THREAD 2000U

typedef struct {
    const char *name;
    lf_status_t (*init)(lf_stack_t *);
} stack_config_t;

typedef struct {
    const char *name;
    lf_status_t (*init)(lf_queue_handle_t *);
} queue_config_t;

static const stack_config_t stack_configs[] = {
    {"treiber-deferred", lf_treiber_stack_init},
    {"treiber-hp", lf_hp_treiber_stack_init},
    {"tagged-treiber", lf_tagged_treiber_stack_init},
    {"tagged-treiber-hp", lf_tagged_hp_treiber_stack_init}
};

static const queue_config_t queue_configs[] = {
    {"ms-deferred", lf_ms_queue_init},
    {"ms-hp", lf_hp_ms_queue_init},
    {"tagged-ms", lf_tagged_ms_queue_init},
    {"tagged-ms-hp", lf_tagged_hp_ms_queue_init}
};

static int test_tagged_helpers(void) {
    int object = 0;
    lf_tagged_ptr_t packed = 0;

    if (lf_tagged_pack(&object, 42U, &packed) != LF_OK) {
        return -1;
    }
    if (lf_tagged_pointer(packed) != &object || lf_tagged_tag(packed) != 42U) {
        return -1;
    }
    return 0;
}

int main(void) {
    unsigned passed = 0U;
    unsigned total = (unsigned)(sizeof(stack_configs) / sizeof(stack_configs[0]) +
                                sizeof(queue_configs) / sizeof(queue_configs[0]));
    size_t i;

    if (test_tagged_helpers() != 0) {
        fprintf(stderr, "lock-free: tagged pointer helpers failed\n");
        return EXIT_FAILURE;
    }
    printf("128-bit atomics lock-free on this host: %s\n",
           lf_atomic_128_is_lock_free() != 0 ? "yes" : "no");

    for (i = 0U; i < sizeof(stack_configs) / sizeof(stack_configs[0]); ++i) {
        lf_stack_t stack;
        int ok = 1;

        printf("  %-20s ", stack_configs[i].name);
        if (stack_configs[i].init(&stack) != LF_OK) {
            ok = 0;
        } else {
            ok &= lf_test_stack_lifo(&stack, ORDER_COUNT) == 0;
            ok &= lf_test_concurrent_stack(&stack, THREAD_COUNT,
                                           OPS_PER_THREAD) == 0;
            ok &= lf_test_mixed_stack(&stack, MIXED_THREAD_COUNT,
                                      MIXED_OPS_PER_THREAD) == 0;
            lf_stack_destroy(&stack);
        }
        printf("%s\n", ok ? "PASS" : "FAIL");
        if (ok) {
            ++passed;
        }
    }

    for (i = 0U; i < sizeof(queue_configs) / sizeof(queue_configs[0]); ++i) {
        lf_queue_handle_t queue;
        int ok = 1;

        printf("  %-20s ", queue_configs[i].name);
        if (queue_configs[i].init(&queue) != LF_OK) {
            ok = 0;
        } else {
            ok &= lf_test_queue_fifo(&queue, ORDER_COUNT) == 0;
            ok &= lf_test_concurrent_queue(&queue, THREAD_COUNT,
                                           OPS_PER_THREAD) == 0;
            ok &= lf_test_mixed_queue(&queue, MIXED_THREAD_COUNT,
                                      MIXED_OPS_PER_THREAD) == 0;
            lf_queue_destroy(&queue);
        }
        printf("%s\n", ok ? "PASS" : "FAIL");
        if (ok) {
            ++passed;
        }
    }

    printf("Phase 4 lock-free checks: %s (%u/%u configurations)\n",
           passed == total ? "PASS" : "FAIL", passed, total);
    printf("  threads=%u ops_per_thread=%u mixed_threads=%u mixed_ops_per_thread=%u order_count=%u\n",
           THREAD_COUNT, OPS_PER_THREAD, MIXED_THREAD_COUNT,
           MIXED_OPS_PER_THREAD, ORDER_COUNT);
    return passed == total ? EXIT_SUCCESS : EXIT_FAILURE;
}
