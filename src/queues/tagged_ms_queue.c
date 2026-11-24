#include "hazard.h"
#include "lock_free.h"
#include "tagged.h"

#include <stdatomic.h>
#include <stdlib.h>

typedef struct lf_tagged_ms_node {
    void *retire_next;
    uintptr_t value;
    _Atomic(lf_tagged_ptr_t) next;
} lf_tagged_ms_node_t;

typedef struct {
    _Atomic(lf_tagged_ptr_t) head;
    _Atomic(lf_tagged_ptr_t) tail;
    lf_hazard_domain_t *domain;
    int use_hp;
} lf_tagged_ms_context_t;

static lf_tagged_ptr_t protect_tagged(lf_hazard_domain_t *domain, int slot,
                                      unsigned index,
                                      _Atomic(lf_tagged_ptr_t) *source) {
    for (;;) {
        lf_tagged_ptr_t packed = atomic_load_explicit(source,
                                                      memory_order_acquire);
        void *ptr = lf_tagged_pointer(packed);
        if (ptr == NULL) {
            lf_hp_clear(domain, slot, index);
            return packed;
        }
        lf_hp_set(domain, slot, index, ptr);
        if (atomic_load_explicit(source, memory_order_acquire) == packed) {
            return packed;
        }
    }
}

static lf_status_t tagged_ms_enqueue(void *context, uintptr_t value) {
    lf_tagged_ms_context_t *queue = (lf_tagged_ms_context_t *)context;
    lf_tagged_ms_node_t *node =
        (lf_tagged_ms_node_t *)lf_malloc(sizeof(*node));
    lf_tagged_ptr_t ignored;
    lf_status_t status;
    int slot;

    if (node == NULL) {
        return LF_NOMEM;
    }
    node->retire_next = NULL;
    node->value = value;
    atomic_init(&node->next, (lf_tagged_ptr_t)0);
    status = lf_tagged_pack(node, 0U, &ignored);
    if (status != LF_OK) {
        free(node);
        return status;
    }
    slot = lf_hp_slot(queue->domain);
    if (slot < 0) {
        free(node);
        return LF_ERROR;
    }

    for (;;) {
        lf_tagged_ptr_t packed_tail;
        lf_tagged_ptr_t packed_next;
        lf_tagged_ms_node_t *tail;
        lf_tagged_ms_node_t *next;

        if (queue->use_hp) {
            packed_tail = protect_tagged(queue->domain, slot, 0, &queue->tail);
        } else {
            packed_tail = atomic_load_explicit(&queue->tail,
                                               memory_order_acquire);
        }
        tail = (lf_tagged_ms_node_t *)lf_tagged_pointer(packed_tail);
        packed_next = atomic_load_explicit(&tail->next, memory_order_acquire);
        next = (lf_tagged_ms_node_t *)lf_tagged_pointer(packed_next);

        if (packed_tail != atomic_load_explicit(&queue->tail,
                                                memory_order_relaxed)) {
            continue;
        }
        if (next == NULL) {
            lf_tagged_ptr_t desired;
            lf_tagged_ptr_t new_tail;
            lf_tagged_ptr_t expected = packed_tail;

            status = lf_tagged_pack(node,
                                    (uint16_t)(lf_tagged_tag(packed_next) + 1U),
                                    &desired);
            if (status != LF_OK) {
                lf_hp_release(queue->domain, slot);
                free(node);
                return status;
            }
            if (!atomic_compare_exchange_weak_explicit(
                    &tail->next, &packed_next, desired,
                    memory_order_release, memory_order_relaxed)) {
                continue;
            }
            (void)lf_tagged_pack(
                node, (uint16_t)(lf_tagged_tag(packed_tail) + 1U), &new_tail);
            (void)atomic_compare_exchange_strong_explicit(
                &queue->tail, &expected, new_tail,
                memory_order_release, memory_order_relaxed);
            if (queue->use_hp) {
                lf_hp_clear(queue->domain, slot, 0);
            }
            lf_hp_release(queue->domain, slot);
            return LF_OK;
        }

        lf_tagged_ptr_t new_tail;
        lf_tagged_ptr_t expected = packed_tail;
        (void)lf_tagged_pack(next,
                             (uint16_t)(lf_tagged_tag(packed_tail) + 1U),
                             &new_tail);
        (void)atomic_compare_exchange_strong_explicit(
            &queue->tail, &expected, new_tail,
            memory_order_release, memory_order_relaxed);
    }
}

static lf_status_t tagged_ms_dequeue(void *context, uintptr_t *value) {
    lf_tagged_ms_context_t *queue = (lf_tagged_ms_context_t *)context;
    int slot;

    if (value == NULL) {
        return LF_INVALID;
    }
    slot = lf_hp_slot(queue->domain);
    if (slot < 0) {
        return LF_ERROR;
    }

    for (;;) {
        lf_tagged_ptr_t packed_head;
        lf_tagged_ptr_t packed_next;
        lf_tagged_ms_node_t *head;
        lf_tagged_ms_node_t *next;
        lf_tagged_ptr_t new_head;
        lf_tagged_ptr_t expected;

        if (queue->use_hp) {
            packed_head = protect_tagged(queue->domain, slot, 0, &queue->head);
        } else {
            packed_head = atomic_load_explicit(&queue->head,
                                               memory_order_acquire);
        }
        head = (lf_tagged_ms_node_t *)lf_tagged_pointer(packed_head);
        if (head == NULL) {
            if (queue->use_hp) {
                lf_hp_clear(queue->domain, slot, 0);
            }
            lf_hp_release(queue->domain, slot);
            return LF_EMPTY;
        }
        packed_next = atomic_load_explicit(&head->next, memory_order_acquire);
        next = (lf_tagged_ms_node_t *)lf_tagged_pointer(packed_next);
        if (packed_head != atomic_load_explicit(&queue->head,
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
            if (protect_tagged(queue->domain, slot, 1, &head->next) !=
                    packed_next ||
                packed_head != atomic_load_explicit(&queue->head,
                                                    memory_order_relaxed)) {
                lf_hp_clear(queue->domain, slot, 1);
                continue;
            }
        }

        (void)lf_tagged_pack(next,
                             (uint16_t)(lf_tagged_tag(packed_head) + 1U),
                             &new_head);
        expected = packed_head;
        if (atomic_compare_exchange_strong_explicit(
                &queue->head, &expected, new_head,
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

static void tagged_ms_destroy(void *context) {
    lf_tagged_ms_context_t *queue = (lf_tagged_ms_context_t *)context;
    lf_tagged_ptr_t packed = atomic_load_explicit(&queue->head,
                                                  memory_order_relaxed);
    lf_tagged_ms_node_t *node = (lf_tagged_ms_node_t *)lf_tagged_pointer(packed);

    while (node != NULL) {
        lf_tagged_ptr_t next_packed = atomic_load_explicit(&node->next,
                                                           memory_order_relaxed);
        lf_tagged_ms_node_t *next =
            (lf_tagged_ms_node_t *)lf_tagged_pointer(next_packed);
        free(node);
        node = next;
    }
    lf_hazard_domain_destroy(queue->domain);
    free(queue);
}

static lf_status_t tagged_ms_init(lf_queue_handle_t *queue, int use_hp) {
    lf_tagged_ms_context_t *context;
    lf_tagged_ms_node_t *dummy;
    lf_tagged_ptr_t packed;

    if (queue == NULL) {
        return LF_INVALID;
    }
    context = (lf_tagged_ms_context_t *)lf_malloc(sizeof(*context));
    if (context == NULL) {
        return LF_NOMEM;
    }
    context->domain = lf_hazard_domain_create();
    if (context->domain == NULL) {
        free(context);
        return LF_NOMEM;
    }
    dummy = (lf_tagged_ms_node_t *)lf_malloc(sizeof(*dummy));
    if (dummy == NULL) {
        lf_hazard_domain_destroy(context->domain);
        free(context);
        return LF_NOMEM;
    }
    dummy->retire_next = NULL;
    dummy->value = 0U;
    atomic_init(&dummy->next, (lf_tagged_ptr_t)0);
    if (lf_tagged_pack(dummy, 0U, &packed) != LF_OK) {
        free(dummy);
        lf_hazard_domain_destroy(context->domain);
        free(context);
        return LF_UNSUPPORTED;
    }
    atomic_init(&context->head, packed);
    atomic_init(&context->tail, packed);
    context->use_hp = use_hp;

    queue->context = context;
    queue->ops.enqueue = tagged_ms_enqueue;
    queue->ops.dequeue = tagged_ms_dequeue;
    queue->ops.destroy = tagged_ms_destroy;
    return LF_OK;
}

lf_status_t lf_tagged_ms_queue_init(lf_queue_handle_t *queue) {
    return tagged_ms_init(queue, 0);
}

lf_status_t lf_tagged_hp_ms_queue_init(lf_queue_handle_t *queue) {
    return tagged_ms_init(queue, 1);
}
