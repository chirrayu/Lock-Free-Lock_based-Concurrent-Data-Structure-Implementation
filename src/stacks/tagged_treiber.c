#include "hazard.h"
#include "lock_free.h"
#include "tagged.h"

#include <stdatomic.h>
#include <stdlib.h>

typedef struct lf_tagged_treiber_node {
    void *retire_next;
    uintptr_t value;
    _Atomic(lf_tagged_ptr_t) next;
} lf_tagged_treiber_node_t;

typedef struct {
    _Atomic(lf_tagged_ptr_t) top;
    lf_hazard_domain_t *domain;
    int use_hp;
} lf_tagged_treiber_context_t;

static lf_status_t tagged_treiber_push(void *context, uintptr_t value) {
    lf_tagged_treiber_context_t *stack = (lf_tagged_treiber_context_t *)context;
    lf_tagged_treiber_node_t *node =
        (lf_tagged_treiber_node_t *)lf_malloc(sizeof(*node));
    lf_tagged_ptr_t old_top;
    lf_tagged_ptr_t node_packed;
    lf_status_t status;

    if (node == NULL) {
        return LF_NOMEM;
    }
    node->retire_next = NULL;
    node->value = value;
    status = lf_tagged_pack(node, 0U, &node_packed);
    if (status != LF_OK) {
        free(node);
        return status;
    }
    (void)node_packed;

    old_top = atomic_load_explicit(&stack->top, memory_order_relaxed);
    for (;;) {
        lf_tagged_ptr_t desired;
        uint16_t next_tag = (uint16_t)(lf_tagged_tag(old_top) + 1U);

        atomic_store_explicit(&node->next, old_top, memory_order_relaxed);
        status = lf_tagged_pack(node, next_tag, &desired);
        if (status != LF_OK) {
            free(node);
            return status;
        }
        if (atomic_compare_exchange_weak_explicit(
                &stack->top, &old_top, desired,
                memory_order_release, memory_order_relaxed)) {
            return LF_OK;
        }
    }
}

static lf_status_t tagged_treiber_pop(void *context, uintptr_t *value) {
    lf_tagged_treiber_context_t *stack = (lf_tagged_treiber_context_t *)context;
    lf_tagged_treiber_node_t *head;
    int slot;

    if (value == NULL) {
        return LF_INVALID;
    }
    slot = lf_hp_slot(stack->domain);
    if (slot < 0) {
        return LF_ERROR;
    }
    for (;;) {
        lf_tagged_ptr_t packed;
        lf_tagged_ptr_t expected;
        lf_tagged_ptr_t next_packed;

        if (stack->use_hp) {
            for (;;) {
                packed = atomic_load_explicit(&stack->top,
                                              memory_order_acquire);
                head = (lf_tagged_treiber_node_t *)lf_tagged_pointer(packed);
                if (head == NULL) {
                    lf_hp_clear(stack->domain, slot, 0);
                    lf_hp_release(stack->domain, slot);
                    return LF_EMPTY;
                }
                lf_hp_set(stack->domain, slot, 0, head);
                if (atomic_load_explicit(&stack->top, memory_order_acquire) ==
                    packed) {
                    break;
                }
            }
        } else {
            packed = atomic_load_explicit(&stack->top, memory_order_acquire);
            head = (lf_tagged_treiber_node_t *)lf_tagged_pointer(packed);
            if (head == NULL) {
                lf_hp_release(stack->domain, slot);
                return LF_EMPTY;
            }
        }

        next_packed = atomic_load_explicit(&head->next, memory_order_acquire);
        expected = packed;
        if (atomic_compare_exchange_weak_explicit(
                &stack->top, &expected, next_packed,
                memory_order_acquire, memory_order_relaxed)) {
            *value = head->value;
            if (stack->use_hp) {
                lf_hp_clear(stack->domain, slot, 0);
                lf_hp_retire(stack->domain, slot, head);
            } else {
                lf_hp_retire_deferred(stack->domain, slot, head);
            }
            lf_hp_release(stack->domain, slot);
            return LF_OK;
        }
    }
}

static void tagged_treiber_destroy(void *context) {
    lf_tagged_treiber_context_t *stack = (lf_tagged_treiber_context_t *)context;
    lf_tagged_ptr_t packed = atomic_load_explicit(&stack->top,
                                                  memory_order_relaxed);
    lf_tagged_treiber_node_t *node =
        (lf_tagged_treiber_node_t *)lf_tagged_pointer(packed);

    while (node != NULL) {
        lf_tagged_ptr_t next_packed = atomic_load_explicit(&node->next,
                                                           memory_order_relaxed);
        lf_tagged_treiber_node_t *next =
            (lf_tagged_treiber_node_t *)lf_tagged_pointer(next_packed);
        free(node);
        node = next;
    }
    lf_hazard_domain_destroy(stack->domain);
    free(stack);
}

static lf_status_t tagged_treiber_init(lf_stack_t *stack, int use_hp) {
    lf_tagged_treiber_context_t *context;

    if (stack == NULL) {
        return LF_INVALID;
    }
    context = (lf_tagged_treiber_context_t *)lf_malloc(sizeof(*context));
    if (context == NULL) {
        return LF_NOMEM;
    }
    context->domain = lf_hazard_domain_create();
    if (context->domain == NULL) {
        free(context);
        return LF_NOMEM;
    }
    atomic_init(&context->top, (lf_tagged_ptr_t)0);
    context->use_hp = use_hp;

    stack->context = context;
    stack->ops.push = tagged_treiber_push;
    stack->ops.pop = tagged_treiber_pop;
    stack->ops.destroy = tagged_treiber_destroy;
    return LF_OK;
}

lf_status_t lf_tagged_treiber_stack_init(lf_stack_t *stack) {
    return tagged_treiber_init(stack, 0);
}

lf_status_t lf_tagged_hp_treiber_stack_init(lf_stack_t *stack) {
    return tagged_treiber_init(stack, 1);
}
