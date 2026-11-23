#ifndef LF_LOCK_BASED_H
#define LF_LOCK_BASED_H

#include "locks.h"
#include "queue.h"
#include "stack.h"

/* Generic single-lock linked-list implementations. */
lf_status_t lf_locked_queue_init(lf_queue_handle_t *queue, lf_lock_kind_t kind);
lf_status_t lf_locked_stack_init(lf_stack_t *stack, lf_lock_kind_t kind);

/* Named convenience constructors for the benchmark configuration table. */
lf_status_t lf_mutex_queue_init(lf_queue_handle_t *queue);
lf_status_t lf_mutex_stack_init(lf_stack_t *stack);
lf_status_t lf_ttas_queue_init(lf_queue_handle_t *queue);
lf_status_t lf_ttas_stack_init(lf_stack_t *stack);
lf_status_t lf_ttas_backoff_queue_init(lf_queue_handle_t *queue);
lf_status_t lf_ttas_backoff_stack_init(lf_stack_t *stack);

#endif
