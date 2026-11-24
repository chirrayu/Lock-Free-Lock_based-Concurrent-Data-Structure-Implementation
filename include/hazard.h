#ifndef LF_HAZARD_H
#define LF_HAZARD_H

#include "common.h"

#include <stdatomic.h>

#define LF_HP_MAX_THREADS 64U
#define LF_HP_PER_THREAD 2U
#define LF_HP_SLOT_COUNT (LF_HP_MAX_THREADS * LF_HP_PER_THREAD)
#define LF_HP_RETIRE_LIMIT (LF_HP_SLOT_COUNT * 2U)

typedef struct lf_hazard_domain lf_hazard_domain_t;

/*
 * A domain belongs to one data structure. Each domain has its own hazard
 * slots and retire lists, so destroying one structure never frees nodes that
 * still belong to another.
 */
lf_hazard_domain_t *lf_hazard_domain_create(void);
void lf_hazard_domain_destroy(lf_hazard_domain_t *domain);

/* Lazily claims a slot for one operation; -1 when no slot is available. */
int lf_hp_slot(lf_hazard_domain_t *domain);

/* Returns an operation's slot after clearing its hazard pointers. */
void lf_hp_release(lf_hazard_domain_t *domain, int slot);

void lf_hp_set(lf_hazard_domain_t *domain, int slot, unsigned index, void *ptr);
void lf_hp_clear(lf_hazard_domain_t *domain, int slot, unsigned index);

/* Publishes and validates a pointer read from an atomic source. */
void *lf_hp_protect(lf_hazard_domain_t *domain, int slot, unsigned index,
                    _Atomic(void *) *source);

/*
 * Retired objects must begin with a `void *retire_next` field; the domain
 * links retired objects intrusively without allocating a wrapper.
 */
void lf_hp_retire(lf_hazard_domain_t *domain, int slot, void *node);
void lf_hp_retire_deferred(lf_hazard_domain_t *domain, int slot, void *node);
void lf_hp_scan(lf_hazard_domain_t *domain, int slot);

#endif
