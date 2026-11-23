#ifndef LF_TEST_HELPERS_H
#define LF_TEST_HELPERS_H

#include "queue.h"
#include "stack.h"

int lf_test_queue_fifo(lf_queue_handle_t *queue, unsigned count);
int lf_test_stack_lifo(lf_stack_t *stack, unsigned count);
int lf_test_concurrent_queue(lf_queue_handle_t *queue, unsigned threads,
                             unsigned ops_per_thread);
int lf_test_concurrent_stack(lf_stack_t *stack, unsigned threads,
                             unsigned ops_per_thread);
int lf_test_mixed_queue(lf_queue_handle_t *queue, unsigned threads,
                        unsigned ops_per_thread);
int lf_test_mixed_stack(lf_stack_t *stack, unsigned threads,
                        unsigned ops_per_thread);

#endif
