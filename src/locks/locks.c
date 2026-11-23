#include "locks.h"

lf_status_t lf_lock_init(lf_lock_t *lock, lf_lock_kind_t kind) {
    if (lock == NULL) {
        return LF_INVALID;
    }
    switch (kind) {
    case LF_LOCK_MUTEX:
        return lf_mutex_lock_init(lock);
    case LF_LOCK_TTAS:
        return lf_ttas_lock_init(lock);
    case LF_LOCK_TTAS_BACKOFF:
        return lf_ttas_backoff_lock_init(lock);
    default:
        return LF_INVALID;
    }
}

void lf_lock_acquire(lf_lock_t *lock) {
    if (lock != NULL && lock->acquire != NULL) {
        lock->acquire(lock->context);
    }
}

void lf_lock_release(lf_lock_t *lock) {
    if (lock != NULL && lock->release != NULL) {
        lock->release(lock->context);
    }
}

void lf_lock_destroy(lf_lock_t *lock) {
    if (lock != NULL && lock->destroy != NULL) {
        lock->destroy(lock->context);
        lock->context = NULL;
        lock->acquire = NULL;
        lock->release = NULL;
        lock->destroy = NULL;
    }
}

const char *lf_lock_kind_name(lf_lock_kind_t kind) {
    switch (kind) {
    case LF_LOCK_MUTEX: return "mutex";
    case LF_LOCK_TTAS: return "ttas";
    case LF_LOCK_TTAS_BACKOFF: return "ttas-backoff";
    default: return "unknown";
    }
}
