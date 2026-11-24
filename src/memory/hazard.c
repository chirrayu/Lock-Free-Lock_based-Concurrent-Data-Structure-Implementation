#include "hazard.h"

#include <stdlib.h>
#include <string.h>

#define LF_HP_TLS_ENTRIES LF_HP_MAX_THREADS

typedef struct {
    void *head;
    unsigned count;
} lf_hp_retire_list_t;

struct lf_hazard_domain {
    _Atomic(void *) hazards[LF_HP_SLOT_COUNT];
    _Atomic unsigned claimed[LF_HP_MAX_THREADS];
    lf_hp_retire_list_t retire[LF_HP_MAX_THREADS];
};

typedef struct {
    lf_hazard_domain_t *domain;
    int slot;
} lf_hp_tls_entry_t;

static _Thread_local lf_hp_tls_entry_t tls_entries[LF_HP_TLS_ENTRIES];
static _Thread_local unsigned tls_entry_count;
static _Thread_local unsigned tls_evict_cursor;
static _Thread_local unsigned tls_owner_token;
static atomic_uint lf_hp_next_token = 1U;

/*
 * A nonzero token identifies one thread's ownership of a claimed slot. Using
 * a token instead of a boolean matters when a domain is destroyed and a new
 * one is allocated at the same address: a stale TLS entry then points at the
 * new domain, but it must not silently inherit another thread's claim.
 */
static unsigned lf_hp_owner_token(void) {
    unsigned token = tls_owner_token;

    if (token == 0U) {
        token = atomic_fetch_add_explicit(&lf_hp_next_token, 1U,
                                          memory_order_relaxed);
        while (token == 0U) {
            token = atomic_fetch_add_explicit(&lf_hp_next_token, 1U,
                                              memory_order_relaxed);
        }
        tls_owner_token = token;
    }
    return token;
}

lf_hazard_domain_t *lf_hazard_domain_create(void) {
    lf_hazard_domain_t *domain =
        (lf_hazard_domain_t *)lf_calloc(1U, sizeof(*domain));
    return domain;
}

void lf_hazard_domain_destroy(lf_hazard_domain_t *domain) {
    unsigned slot;

    if (domain == NULL) {
        return;
    }
    for (slot = 0U; slot < LF_HP_MAX_THREADS; ++slot) {
        void *node = domain->retire[slot].head;
        while (node != NULL) {
            void *next = *(void **)node;
            free(node);
            node = next;
        }
        domain->retire[slot].head = NULL;
        domain->retire[slot].count = 0U;
    }
    free(domain);
}

int lf_hp_slot(lf_hazard_domain_t *domain) {
    unsigned token = lf_hp_owner_token();
    unsigned tls_index = tls_entry_count;
    unsigned i;

    if (domain == NULL) {
        return -1;
    }

    for (i = 0U; i < tls_entry_count; ++i) {
        int slot = tls_entries[i].slot;
        unsigned expected;

        if (tls_entries[i].domain != domain || slot < 0 ||
            (unsigned)slot >= LF_HP_MAX_THREADS) {
            continue;
        }
        if (atomic_load_explicit(&domain->claimed[(unsigned)slot],
                                 memory_order_acquire) == token) {
            return slot;
        }
        expected = 0U;
        if (atomic_compare_exchange_strong_explicit(
                &domain->claimed[(unsigned)slot], &expected, token,
                memory_order_acq_rel, memory_order_relaxed)) {
            return slot;
        }
        /* Cached slot belongs to another thread in this domain. Reuse entry. */
        tls_index = i;
        break;
    }

    if (tls_index >= LF_HP_TLS_ENTRIES) {
        /*
         * No cached entry for this domain and no spare entry. Overwrite a
         * round-robin entry instead of failing the operation. The old domain
         * may already have been freed, so its claimed slot is not touched here;
         * live domains are always released explicitly by lf_hp_release().
         */
        tls_index = tls_evict_cursor % tls_entry_count;
        tls_evict_cursor = (tls_evict_cursor + 1U) % tls_entry_count;
    }

    for (i = 0U; i < LF_HP_MAX_THREADS; ++i) {
        unsigned expected = 0U;
        if (atomic_compare_exchange_strong_explicit(
                &domain->claimed[i], &expected, token,
                memory_order_acq_rel, memory_order_relaxed)) {
            tls_entries[tls_index].domain = domain;
            tls_entries[tls_index].slot = (int)i;
            if (tls_index == tls_entry_count) {
                ++tls_entry_count;
            }
            return (int)i;
        }
    }
    return -1;
}

void lf_hp_release(lf_hazard_domain_t *domain, int slot) {
    if (domain == NULL || slot < 0 || (unsigned)slot >= LF_HP_MAX_THREADS) {
        return;
    }
    if (atomic_load_explicit(&domain->claimed[(unsigned)slot],
                             memory_order_acquire) != lf_hp_owner_token()) {
        return;
    }
    lf_hp_clear(domain, slot, 0);
    lf_hp_clear(domain, slot, 1);
    atomic_store_explicit(&domain->claimed[(unsigned)slot], 0U,
                          memory_order_release);
}

void lf_hp_set(lf_hazard_domain_t *domain, int slot, unsigned index, void *ptr) {
    if (domain == NULL || slot < 0 || (unsigned)slot >= LF_HP_MAX_THREADS ||
        index >= LF_HP_PER_THREAD) {
        return;
    }
    atomic_store_explicit(
        &domain->hazards[(unsigned)slot * LF_HP_PER_THREAD + index],
        ptr, memory_order_seq_cst);
}

void lf_hp_clear(lf_hazard_domain_t *domain, int slot, unsigned index) {
    lf_hp_set(domain, slot, index, NULL);
}

void *lf_hp_protect(lf_hazard_domain_t *domain, int slot, unsigned index,
                    _Atomic(void *) *source) {
    void *candidate;

    if (domain == NULL || source == NULL || slot < 0 ||
        (unsigned)slot >= LF_HP_MAX_THREADS || index >= LF_HP_PER_THREAD) {
        return NULL;
    }
    for (;;) {
        candidate = atomic_load_explicit(source, memory_order_acquire);
        lf_hp_set(domain, slot, index, candidate);
        if (atomic_load_explicit(source, memory_order_acquire) == candidate) {
            return candidate;
        }
    }
}

void lf_hp_scan(lf_hazard_domain_t *domain, int slot) {
    void *protected_nodes[LF_HP_SLOT_COUNT];
    unsigned protected_count = 0U;
    lf_hp_retire_list_t *list;
    void *node;
    void *kept = NULL;
    unsigned kept_count = 0U;
    unsigned i;

    if (domain == NULL || slot < 0 || (unsigned)slot >= LF_HP_MAX_THREADS) {
        return;
    }
    for (i = 0U; i < LF_HP_SLOT_COUNT; ++i) {
        void *ptr = atomic_load_explicit(&domain->hazards[i],
                                         memory_order_acquire);
        if (ptr != NULL) {
            protected_nodes[protected_count++] = ptr;
        }
    }

    list = &domain->retire[(unsigned)slot];
    node = list->head;
    while (node != NULL) {
        void *next = *(void **)node;
        unsigned k;
        int is_protected = 0;
        for (k = 0U; k < protected_count; ++k) {
            if (protected_nodes[k] == node) {
                is_protected = 1;
                break;
            }
        }
        if (is_protected) {
            *(void **)node = kept;
            kept = node;
            ++kept_count;
        } else {
            free(node);
        }
        node = next;
    }
    list->head = kept;
    list->count = kept_count;
}

static void retire_node(lf_hazard_domain_t *domain, int slot, void *node) {
    lf_hp_retire_list_t *list;

    if (domain == NULL || node == NULL || slot < 0 ||
        (unsigned)slot >= LF_HP_MAX_THREADS) {
        return;
    }
    list = &domain->retire[(unsigned)slot];
    *(void **)node = list->head;
    list->head = node;
    ++list->count;
}

void lf_hp_retire(lf_hazard_domain_t *domain, int slot, void *node) {
    retire_node(domain, slot, node);
    if (domain != NULL && slot >= 0 && (unsigned)slot < LF_HP_MAX_THREADS &&
        domain->retire[(unsigned)slot].count >= LF_HP_RETIRE_LIMIT) {
        lf_hp_scan(domain, slot);
    }
}

void lf_hp_retire_deferred(lf_hazard_domain_t *domain, int slot, void *node) {
    retire_node(domain, slot, node);
}
