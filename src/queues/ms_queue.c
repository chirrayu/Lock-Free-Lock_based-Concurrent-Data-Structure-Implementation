#include "hazard.h"
#include "lock_free.h"

#include <stdatomic.h>
#include <stdlib.h>

typedef struct lf_ms_node {
    void *retire_next;
    uintptr_t value;
    _Atomic(void *) next;
} lf_ms_node_t;

typedef struct {
    _Atomic(void *) head;
    _Atomic(void *) tail;
    lf_hazard_domain_t *domain;
    int use_hp;
} lf_ms_context_t;

static lf_status_t ms_enqueue(void *context, uintptr_t value) {
    lf_ms_context_t *queue = (lf_ms_context_t *)context;
    lf_ms_node_t *node = (lf_ms_node_t *)lf_malloc(sizeof(*node));
    int slot;

    if (node == NULL) {
        return LF_NOMEM;
    }
    node->retire_next = NULL;
    node->value = value;
    atomic_init(&node->next, NULL);

    slot = lf_hp_slot(queue->domain);
    if (slot < 0) {
        free(node);
        return LF_ERROR;
    }

    for (;;) {
        lf_ms_node_t *tail;
        lf_ms_node_t *next;

        if (queue->use_hp) {
            tail = (lf_ms_node_t *)lf_hp_protect(queue->domain, slot, 0,
                                                 &queue->tail);
        } else {
            tail = (lf_ms_node_t *)atomic_load_explicit(&queue->tail,
                                                        memory_order_acquire);
        }
        next = (lf_ms_node_t *)atomic_load_explicit(&tail->next,
                                                    memory_order_acquire);
        if (tail != (lf_ms_node_t *)atomic_load_explicit(&queue->tail,
                                                         memory_order_relaxed)) {
            continue;
        }
        if (next == NULL) {
            void *expected_next = NULL;
            if (atomic_compare_exchange_weak_explicit(
                    &tail->next, &expected_next, node,
                    memory_order_release, memory_order_relaxed)) {
                void *expected_tail = tail;
                (void)atomic_compare_exchange_strong_explicit(
                    &queue->tail, &expected_tail, node,
                    memory_order_release, memory_order_relaxed);
                if (queue->use_hp) {
                    lf_hp_clear(queue->domain, slot, 0);
                }
                lf_hp_release(queue->domain, slot);
                return LF_OK;
            }
        } else {
            void *expected_tail = tail;
            (void)atomic_compare_exchange_strong_explicit(
                &queue->tail, &expected_tail, next,
                memory_order_release, memory_order_relaxed);
        }
    }
}

static lf_status_t ms_dequeue(void *context, uintptr_t *value) {
    lf_ms_context_t *queue = (lf_ms_context_t *)context;
    int slot;

    if (value == NULL) {
        return LF_INVALID;
    }
    slot = lf_hp_slot(queue->domain);
    if (slot < 0) {
        return LF_ERROR;
    }

    for (;;) {
        lf_ms_node_t *head;
        lf_ms_node_t *next;

        if (queue->use_hp) {
            head = (lf_ms_node_t *)lf_hp_protect(queue->domain, slot, 0,
                                                 &queue->head);
        } else {
            head = (lf_ms_node_t *)atomic_load_explicit(&queue->head,
                                                        memory_order_acquire);
        }
        next = (lf_ms_node_t *)atomic_load_explicit(&head->next,
                                                    memory_order_acquire);
        if (head != (lf_ms_node_t *)atomic_load_explicit(&queue->head,
                                                         memory_order_relaxed)) {
            continue;
        }
        if (next == NULL) {
            if (queue->use_hp) {
                lf_hp_clear(queue->domain, slot, 0);
            }
            lf_hp_release(queue->domain, slot);
            return LF_EMPTY;
        }
        if (queue->use_hp) {
            lf_ms_node_t *protected_next =
                (lf_ms_node_t *)lf_hp_protect(queue->domain, slot, 1,
                                              &head->next);
            if (head != (lf_ms_node_t *)atomic_load_explicit(
                            &queue->head, memory_order_relaxed) ||
                protected_next != next) {
                lf_hp_clear(queue->domain, slot, 1);
                continue;
            }
        }

        void *expected_head = head;
        if (atomic_compare_exchange_strong_explicit(
                &queue->head, &expected_head, next,
                memory_order_acquire, memory_order_relaxed)) {
            *value = next->value;
            if (queue->use_hp) {
                lf_hp_clear(queue->domain, slot, 0);
                lf_hp_clear(queue->domain, slot, 1);
                lf_hp_retire(queue->domain, slot, head);
            } else {
                lf_hp_retire_deferred(queue->domain, slot, head);
            }
            lf_hp_release(queue->domain, slot);
            return LF_OK;
        }
        if (queue->use_hp) {
            lf_hp_clear(queue->domain, slot, 1);
        }
    }
}

static void ms_destroy(void *context) {
    lf_ms_context_t *queue = (lf_ms_context_t *)context;
    lf_ms_node_t *node = (lf_ms_node_t *)atomic_load_explicit(&queue->head,
                                                              memory_order_relaxed);

    while (node != NULL) {
        lf_ms_node_t *next = (lf_ms_node_t *)atomic_load_explicit(&node->next,
                                                                  memory_order_relaxed);
        free(node);
        node = next;
    }
    lf_hazard_domain_destroy(queue->domain);
    free(queue);
}

static lf_status_t ms_init(lf_queue_handle_t *queue, int use_hp) {
    lf_ms_context_t *context;
    lf_ms_node_t *dummy;

    if (queue == NULL) {
        return LF_INVALID;
    }
    context = (lf_ms_context_t *)lf_malloc(sizeof(*context));
    if (context == NULL) {
        return LF_NOMEM;
    }
    context->domain = lf_hazard_domain_create();
    if (context->domain == NULL) {
        free(context);
        return LF_NOMEM;
    }
    dummy = (lf_ms_node_t *)lf_malloc(sizeof(*dummy));
    if (dummy == NULL) {
        lf_hazard_domain_destroy(context->domain);
        free(context);
        return LF_NOMEM;
    }
    dummy->retire_next = NULL;
    dummy->value = 0U;
    atomic_init(&dummy->next, NULL);
    atomic_init(&context->head, dummy);
    atomic_init(&context->tail, dummy);
    context->use_hp = use_hp;

    queue->context = context;
    queue->ops.enqueue = ms_enqueue;
    queue->ops.dequeue = ms_dequeue;
    queue->ops.destroy = ms_destroy;
    return LF_OK;
}

lf_status_t lf_ms_queue_init(lf_queue_handle_t *queue) {
    return ms_init(queue, 0);
}

lf_status_t lf_hp_ms_queue_init(lf_queue_handle_t *queue) {
    return ms_init(queue, 1);
}
