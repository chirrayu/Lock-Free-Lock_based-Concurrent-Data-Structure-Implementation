#ifndef LF_STACK_H
#define LF_STACK_H

#include "common.h"

typedef struct lf_stack {
    void *context;
    struct {
        lf_status_t (*push)(void *context, uintptr_t value);
        lf_status_t (*pop)(void *context, uintptr_t *value);
        void (*destroy)(void *context);
    } ops;
} lf_stack_t;

static inline lf_status_t lf_stack_push(lf_stack_t *stack, uintptr_t value) {
    return stack != NULL && stack->ops.push != NULL
               ? stack->ops.push(stack->context, value)
               : LF_INVALID;
}

static inline lf_status_t lf_stack_pop(lf_stack_t *stack, uintptr_t *value) {
    return stack != NULL && stack->ops.pop != NULL
               ? stack->ops.pop(stack->context, value)
               : LF_INVALID;
}

static inline void lf_stack_destroy(lf_stack_t *stack) {
    if (stack != NULL && stack->ops.destroy != NULL) {
        stack->ops.destroy(stack->context);
        stack->context = NULL;
    }
}

#endif
