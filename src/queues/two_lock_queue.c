#include "two_lock_queue.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>

typedef struct lf_two_lock_node {
    uintptr_t value;
    /*
     * next is written by enqueuers holding tail_lock and read by dequeuers
     * holding head_lock. Different locks mean a plain pointer would be a C11
     * data race; release/acquire also publishes value to the dequeuer.
     */
    _Atomic(struct lf_two_lock_node *) next;
} lf_two_lock_node_t;

typedef struct {
    pthread_mutex_t head_lock;
    pthread_mutex_t tail_lock;
    lf_two_lock_node_t *head; /* always a dummy node */
    lf_two_lock_node_t *tail; /* last node, may equal head when empty */
} lf_two_lock_context_t;

static lf_status_t two_lock_enqueue(void *context, uintptr_t value) {
    lf_two_lock_context_t *queue = (lf_two_lock_context_t *)context;
    lf_two_lock_node_t *node = (lf_two_lock_node_t *)lf_malloc(sizeof(*node));
    lf_two_lock_node_t *tail;

    if (node == NULL) {
        return LF_NOMEM;
    }
    node->value = value;
    atomic_init(&node->next, NULL);

    (void)pthread_mutex_lock(&queue->tail_lock);
    tail = queue->tail;
    atomic_store_explicit(&tail->next, node, memory_order_release);
    queue->tail = node;
    (void)pthread_mutex_unlock(&queue->tail_lock);
    return LF_OK;
}

static lf_status_t two_lock_dequeue(void *context, uintptr_t *value) {
    lf_two_lock_context_t *queue = (lf_two_lock_context_t *)context;
    lf_two_lock_node_t *old_head;
    lf_two_lock_node_t *new_head;

    if (value == NULL) {
        return LF_INVALID;
    }
    (void)pthread_mutex_lock(&queue->head_lock);
    old_head = queue->head;
    new_head = atomic_load_explicit(&old_head->next, memory_order_acquire);
    if (new_head == NULL) {
        (void)pthread_mutex_unlock(&queue->head_lock);
        return LF_EMPTY;
    }
    *value = new_head->value;
    queue->head = new_head;
    (void)pthread_mutex_unlock(&queue->head_lock);

    /* Safe: tail can never point to old_head once new_head exists. */
    free(old_head);
    return LF_OK;
}

static void two_lock_destroy(void *context) {
    lf_two_lock_context_t *queue = (lf_two_lock_context_t *)context;
    lf_two_lock_node_t *node = queue->head;

    while (node != NULL) {
        lf_two_lock_node_t *next =
            atomic_load_explicit(&node->next, memory_order_relaxed);
        free(node);
        node = next;
    }
    (void)pthread_mutex_destroy(&queue->head_lock);
    (void)pthread_mutex_destroy(&queue->tail_lock);
    free(queue);
}

lf_status_t lf_two_lock_queue_init(lf_queue_handle_t *queue) {
    lf_two_lock_context_t *context;
    lf_two_lock_node_t *dummy;

    if (queue == NULL) {
        return LF_INVALID;
    }
    context = (lf_two_lock_context_t *)lf_malloc(sizeof(*context));
    if (context == NULL) {
        return LF_NOMEM;
    }
    if (pthread_mutex_init(&context->head_lock, NULL) != 0) {
        free(context);
        return LF_ERROR;
    }
    if (pthread_mutex_init(&context->tail_lock, NULL) != 0) {
        (void)pthread_mutex_destroy(&context->head_lock);
        free(context);
        return LF_ERROR;
    }
    dummy = (lf_two_lock_node_t *)lf_malloc(sizeof(*dummy));
    if (dummy == NULL) {
        (void)pthread_mutex_destroy(&context->head_lock);
        (void)pthread_mutex_destroy(&context->tail_lock);
        free(context);
        return LF_NOMEM;
    }
    dummy->value = 0U;
    atomic_init(&dummy->next, NULL);
    context->head = dummy;
    context->tail = dummy;

    queue->context = context;
    queue->ops.enqueue = two_lock_enqueue;
    queue->ops.dequeue = two_lock_dequeue;
    queue->ops.destroy = two_lock_destroy;
    return LF_OK;
}
