#include "lock_based.h"

#include <stdlib.h>

typedef struct lf_locked_stack_node {
    uintptr_t value;
    struct lf_locked_stack_node *next;
} lf_locked_stack_node_t;

typedef struct {
    lf_lock_t lock;
    lf_locked_stack_node_t *top;
} lf_locked_stack_context_t;

static lf_status_t locked_stack_push(void *context, uintptr_t value) {
    lf_locked_stack_context_t *stack = (lf_locked_stack_context_t *)context;
    lf_locked_stack_node_t *node = (lf_locked_stack_node_t *)lf_malloc(sizeof(*node));

    if (node == NULL) {
        return LF_NOMEM;
    }
    node->value = value;

    lf_lock_acquire(&stack->lock);
    node->next = stack->top;
    stack->top = node;
    lf_lock_release(&stack->lock);
    return LF_OK;
}

static lf_status_t locked_stack_pop(void *context, uintptr_t *value) {
    lf_locked_stack_context_t *stack = (lf_locked_stack_context_t *)context;
    lf_locked_stack_node_t *node;

    if (value == NULL) {
        return LF_INVALID;
    }
    lf_lock_acquire(&stack->lock);
    node = stack->top;
    if (node == NULL) {
        lf_lock_release(&stack->lock);
        return LF_EMPTY;
    }
    *value = node->value;
    stack->top = node->next;
    lf_lock_release(&stack->lock);

    free(node);
    return LF_OK;
}

static void locked_stack_destroy(void *context) {
    lf_locked_stack_context_t *stack = (lf_locked_stack_context_t *)context;
    lf_locked_stack_node_t *node = stack->top;

    while (node != NULL) {
        lf_locked_stack_node_t *next = node->next;
        free(node);
        node = next;
    }
    lf_lock_destroy(&stack->lock);
    free(stack);
}

lf_status_t lf_locked_stack_init(lf_stack_t *stack, lf_lock_kind_t kind) {
    lf_locked_stack_context_t *context;
    lf_status_t status;

    if (stack == NULL) {
        return LF_INVALID;
    }
    context = (lf_locked_stack_context_t *)lf_malloc(sizeof(*context));
    if (context == NULL) {
        return LF_NOMEM;
    }
    status = lf_lock_init(&context->lock, kind);
    if (status != LF_OK) {
        free(context);
        return status;
    }
    context->top = NULL;

    stack->context = context;
    stack->ops.push = locked_stack_push;
    stack->ops.pop = locked_stack_pop;
    stack->ops.destroy = locked_stack_destroy;
    return LF_OK;
}

lf_status_t lf_mutex_stack_init(lf_stack_t *stack) {
    return lf_locked_stack_init(stack, LF_LOCK_MUTEX);
}

lf_status_t lf_ttas_stack_init(lf_stack_t *stack) {
    return lf_locked_stack_init(stack, LF_LOCK_TTAS);
}

lf_status_t lf_ttas_backoff_stack_init(lf_stack_t *stack) {
    return lf_locked_stack_init(stack, LF_LOCK_TTAS_BACKOFF);
}
