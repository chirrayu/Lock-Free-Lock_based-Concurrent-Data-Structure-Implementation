#ifndef LF_TWO_LOCK_QUEUE_H
#define LF_TWO_LOCK_QUEUE_H

#include "queue.h"

/* Michael-Scott-style queue with independent head and tail locks. */
lf_status_t lf_two_lock_queue_init(lf_queue_handle_t *queue);

#endif
