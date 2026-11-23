#include "locks.h"

#include <pthread.h>
#include <stdlib.h>

typedef struct {
    pthread_mutex_t mutex;
} lf_mutex_context_t;

static void mutex_acquire(void *context) {
    (void)pthread_mutex_lock(&((lf_mutex_context_t *)context)->mutex);
}

static void mutex_release(void *context) {
    (void)pthread_mutex_unlock(&((lf_mutex_context_t *)context)->mutex);
}

static void mutex_destroy(void *context) {
    lf_mutex_context_t *mutex_context = (lf_mutex_context_t *)context;
    (void)pthread_mutex_destroy(&mutex_context->mutex);
    free(mutex_context);
}

lf_status_t lf_mutex_lock_init(lf_lock_t *lock) {
    lf_mutex_context_t *mutex_context;
    int rc;

    if (lock == NULL) {
        return LF_INVALID;
    }
    mutex_context = (lf_mutex_context_t *)lf_malloc(sizeof(*mutex_context));
    if (mutex_context == NULL) {
        return LF_NOMEM;
    }
    rc = pthread_mutex_init(&mutex_context->mutex, NULL);
    if (rc != 0) {
        free(mutex_context);
        return LF_ERROR;
    }

    lock->context = mutex_context;
    lock->acquire = mutex_acquire;
    lock->release = mutex_release;
    lock->destroy = mutex_destroy;
    return LF_OK;
}
