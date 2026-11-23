#ifndef LF_LOCK_FREE_H
#define LF_LOCK_FREE_H

#include "queue.h"
#include "stack.h"

/*
 * Treiber stack variants. The untagged version uses deferred retirement
 * (unbounded memory); the hp versions reclaim memory with hazard pointers.
 */
lf_status_t lf_treiber_stack_init(lf_stack_t *stack);
lf_status_t lf_hp_treiber_stack_init(lf_stack_t *stack);
lf_status_t lf_tagged_treiber_stack_init(lf_stack_t *stack);
lf_status_t lf_tagged_hp_treiber_stack_init(lf_stack_t *stack);

/* Michael-Scott queue variants with the same reclamation distinction. */
lf_status_t lf_ms_queue_init(lf_queue_handle_t *queue);
lf_status_t lf_hp_ms_queue_init(lf_queue_handle_t *queue);
lf_status_t lf_tagged_ms_queue_init(lf_queue_handle_t *queue);
lf_status_t lf_tagged_hp_ms_queue_init(lf_queue_handle_t *queue);

#endif
