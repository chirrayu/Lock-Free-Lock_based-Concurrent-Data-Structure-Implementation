# Algorithm notes

This file grows with each phase. It records what is implemented and why, not
what is merely planned.

## Phase 2 — lock-based structures

### Mutex / TTAS / TTAS-backoff queue and stack

Both structures use one lock for the whole object.

- **Queue:** a singly linked list with a dummy head and a tail pointer.
  `enqueue` allocates outside the critical section, links at the tail and
  updates `tail` under the lock. `dequeue` removes `head->next`, and moves
  `tail` back to the dummy head if the last real node was removed. This gives
  FIFO order and O(1) operations.
- **Stack:** a singly linked list with a `top` pointer. `push` allocates
  outside the critical section and links at `top` under the lock; `pop` reads
  `top`, advances it and frees the removed node. This gives LIFO order and
  O(1) operations.
- **Allocation failure** is returned as `LF_NOMEM` before the lock is taken,
  so a failed allocation never leaves the structure half modified.
- **Empty and invalid inputs** return `LF_EMPTY` and `LF_INVALID`.

The lock is pluggable through `lf_lock_t`:

| Kind | Behaviour |
|---|---|
| `LF_LOCK_MUTEX` | `pthread_mutex_t`; blocks the contended thread, trading a context switch for no CPU spinning. |
| `LF_LOCK_TTAS` | Spins on a relaxed load of `flag` while held, then uses an acquiring CAS (`memory_order_acquire`, failure `relaxed`). Release uses `memory_order_release`. Redundant coherence traffic is lower than naive TAS. |
| `LF_LOCK_TTAS_BACKOFF` | Same, but pauses exponentially (1, 2, 4, ... up to 64 `pause` instructions) after each failed observation or failed CAS. Reduces CAS collisions but is not fair. |

The acquire/release pair on the spinlocks is what makes the protected linked
list safe: the unlock's release store publishes node writes, and the next
lock's acquire CAS makes them visible. The relaxed spinning load is only a
hint and never publishes data.

### Correctness strategy

`tests/test_lock_based.c` checks three independent properties for every lock
kind:

1. **Mutual exclusion** — 8 threads each increment a deliberately non-atomic
   counter 20,000 times under the lock; the final value must equal 160,000.
2. **Sequential ordering** — 1,024 enqueues/pushes followed by
   dequeues/pops must return values in FIFO/LIFO order; a further operation
   must return `LF_EMPTY` and a NULL output pointer must return `LF_INVALID`.
3. **Concurrent integrity** — 8 threads insert 5,000 unique values each, then
   8 threads remove everything. An atomic bitmap detects any lost, duplicated
   or out-of-range value.

Observed result: 3/3 configurations PASS, including 20 consecutive repeated
runs of the concurrent test. No performance claim is made; benchmarks are a
later phase.

### Known limitations

- Spinlocks can starve threads and can waste CPU when oversubscribed; this is
  a measurement question for Phase 7/8, not an assumption.
- The queue/stack logic is identical across lock kinds, so any difference
  later comes from the lock, not from the structure.
- No lock-free code exists yet.
