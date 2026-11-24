#include "hazard.h"
#include "lock_free.h"

#include <stdatomic.h>
#include <stdlib.h>

typedef struct lf_treiber_node {
    void *retire_next;
    uintptr_t value;
    struct lf_treiber_node *next; /* written before publication only */
} lf_treiber_node_t;

typedef struct {
    _Atomic(void *) top;
    lf_hazard_domain_t *domain;
    int use_hp;
} lf_treiber_context_t;

static lf_status_t treiber_push(void *context, uintptr_t value) {
    lf_treiber_context_t *stack = (lf_treiber_context_t *)context;
    lf_treiber_node_t *node = (lf_treiber_node_t *)lf_malloc(sizeof(*node));
    void *old_top;

    if (node == NULL) {
        return LF_NOMEM;
    }
    node->retire_next = NULL;
    node->value = value;

    old_top = atomic_load_explicit(&stack->top, memory_order_relaxed);
    for (;;) {
        node->next = (lf_treiber_node_t *)old_top;
        if (atomic_compare_exchange_weak_explicit(
                &stack->top, &old_top, node,
                memory_order_release, memory_order_relaxed)) {
            return LF_OK;
        }
    }
}

static lf_status_t treiber_pop(void *context, uintptr_t *value) {
    lf_treiber_context_t *stack = (lf_treiber_context_t *)context;
    lf_treiber_node_t *head;
    int slot;

    if (value == NULL) {
        return LF_INVALID;
    }
    slot = lf_hp_slot(stack->domain);
    if (slot < 0) {
        return LF_ERROR;
    }
    for (;;) {
        void *expected;

        if (stack->use_hp) {
            head = (lf_treiber_node_t *)lf_hp_protect(stack->domain, slot, 0,
                                                      &stack->top);
        } else {
            head = (lf_treiber_node_t *)atomic_load_explicit(
                &stack->top, memory_order_acquire);
        }
        if (head == NULL) {
            if (stack->use_hp) {
                lf_hp_clear(stack->domain, slot, 0);
            }
            lf_hp_release(stack->domain, slot);
            return LF_EMPTY;
        }

        expected = head;
        if (atomic_compare_exchange_weak_explicit(
                &stack->top, &expected, head->next,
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

static void treiber_destroy(void *context) {
    lf_treiber_context_t *stack = (lf_treiber_context_t *)context;
    lf_treiber_node_t *node = (lf_treiber_node_t *)atomic_load_explicit(
        &stack->top, memory_order_relaxed);

    while (node != NULL) {
        lf_treiber_node_t *next = node->next;
        free(node);
        node = next;
    }
    lf_hazard_domain_destroy(stack->domain);
    free(stack);
}

static lf_status_t treiber_init(lf_stack_t *stack, int use_hp) {
    lf_treiber_context_t *context;

    if (stack == NULL) {
        return LF_INVALID;
    }
    context = (lf_treiber_context_t *)lf_malloc(sizeof(*context));
    if (context == NULL) {
        return LF_NOMEM;
    }
    context->domain = lf_hazard_domain_create();
    if (context->domain == NULL) {
        free(context);
        return LF_NOMEM;
    }
    atomic_init(&context->top, NULL);
    context->use_hp = use_hp;

    stack->context = context;
    stack->ops.push = treiber_push;
    stack->ops.pop = treiber_pop;
    stack->ops.destroy = treiber_destroy;
    return LF_OK;
}

lf_status_t lf_treiber_stack_init(lf_stack_t *stack) {
    return treiber_init(stack, 0);
}

lf_status_t lf_hp_treiber_stack_init(lf_stack_t *stack) {
    return treiber_init(stack, 1);
}
