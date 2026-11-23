#include "lock_based.h"

#include <stdlib.h>

typedef struct lf_locked_queue_node {
    uintptr_t value;
    struct lf_locked_queue_node *next;
} lf_locked_queue_node_t;

typedef struct {
    lf_lock_t lock;
    lf_locked_queue_node_t *head; /* dummy node */
    lf_locked_queue_node_t *tail;
} lf_locked_queue_context_t;

static lf_status_t locked_queue_enqueue(void *context, uintptr_t value) {
    lf_locked_queue_context_t *queue = (lf_locked_queue_context_t *)context;
    lf_locked_queue_node_t *node = (lf_locked_queue_node_t *)lf_malloc(sizeof(*node));

    if (node == NULL) {
        return LF_NOMEM;
    }
    node->value = value;
    node->next = NULL;

    lf_lock_acquire(&queue->lock);
    queue->tail->next = node;
    queue->tail = node;
    lf_lock_release(&queue->lock);
    return LF_OK;
}

static lf_status_t locked_queue_dequeue(void *context, uintptr_t *value) {
    lf_locked_queue_context_t *queue = (lf_locked_queue_context_t *)context;
    lf_locked_queue_node_t *node;

    if (value == NULL) {
        return LF_INVALID;
    }
    lf_lock_acquire(&queue->lock);
    node = queue->head->next;
    if (node == NULL) {
        lf_lock_release(&queue->lock);
        return LF_EMPTY;
    }
    *value = node->value;
    queue->head->next = node->next;
    if (queue->tail == node) {
        queue->tail = queue->head;
    }
    lf_lock_release(&queue->lock);

    free(node);
    return LF_OK;
}

static void locked_queue_destroy(void *context) {
    lf_locked_queue_context_t *queue = (lf_locked_queue_context_t *)context;
    lf_locked_queue_node_t *node = queue->head;

    while (node != NULL) {
        lf_locked_queue_node_t *next = node->next;
        free(node);
        node = next;
    }
    lf_lock_destroy(&queue->lock);
    free(queue);
}

lf_status_t lf_locked_queue_init(lf_queue_handle_t *queue, lf_lock_kind_t kind) {
    lf_locked_queue_context_t *context;
    lf_status_t status;

    if (queue == NULL) {
        return LF_INVALID;
    }
    context = (lf_locked_queue_context_t *)lf_malloc(sizeof(*context));
    if (context == NULL) {
        return LF_NOMEM;
    }
    status = lf_lock_init(&context->lock, kind);
    if (status != LF_OK) {
        free(context);
        return status;
    }
    context->head = (lf_locked_queue_node_t *)lf_malloc(sizeof(*context->head));
    if (context->head == NULL) {
        lf_lock_destroy(&context->lock);
        free(context);
        return LF_NOMEM;
    }
    context->head->value = 0U;
    context->head->next = NULL;
    context->tail = context->head;

    queue->context = context;
    queue->ops.enqueue = locked_queue_enqueue;
    queue->ops.dequeue = locked_queue_dequeue;
    queue->ops.destroy = locked_queue_destroy;
    return LF_OK;
}

lf_status_t lf_mutex_queue_init(lf_queue_handle_t *queue) {
    return lf_locked_queue_init(queue, LF_LOCK_MUTEX);
}

lf_status_t lf_ttas_queue_init(lf_queue_handle_t *queue) {
    return lf_locked_queue_init(queue, LF_LOCK_TTAS);
}

lf_status_t lf_ttas_backoff_queue_init(lf_queue_handle_t *queue) {
    return lf_locked_queue_init(queue, LF_LOCK_TTAS_BACKOFF);
}
