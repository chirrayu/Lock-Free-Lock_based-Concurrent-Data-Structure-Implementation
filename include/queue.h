#ifndef LF_QUEUE_H
#define LF_QUEUE_H

#include "common.h"

typedef struct lf_queue lf_queue_t;

typedef struct {
    lf_status_t (*enqueue)(void *context, uintptr_t value);
    lf_status_t (*dequeue)(void *context, uintptr_t *value);
    void (*destroy)(void *context);
} lf_queue_ops_t;

typedef struct {
    void *context;
    lf_queue_ops_t ops;
} lf_queue_handle_t;

static inline lf_status_t lf_queue_enqueue(lf_queue_handle_t *queue,
                                           uintptr_t value) {
    return queue != NULL && queue->ops.enqueue != NULL
               ? queue->ops.enqueue(queue->context, value)
               : LF_INVALID;
}

static inline lf_status_t lf_queue_dequeue(lf_queue_handle_t *queue,
                                           uintptr_t *value) {
    return queue != NULL && queue->ops.dequeue != NULL
               ? queue->ops.dequeue(queue->context, value)
               : LF_INVALID;
}

static inline void lf_queue_destroy(lf_queue_handle_t *queue) {
    if (queue != NULL && queue->ops.destroy != NULL) {
        queue->ops.destroy(queue->context);
        queue->context = NULL;
    }
}

#endif
