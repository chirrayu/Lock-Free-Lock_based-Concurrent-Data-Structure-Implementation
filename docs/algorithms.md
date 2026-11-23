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

## Phase 3 — two-lock Michael-Scott-style queue

### Algorithm

`src/queues/two_lock_queue.c` keeps a dummy head and a tail pointer, with two
independent `pthread_mutex_t` objects:

- `enqueue` locks **only** `tail_lock`, links `tail->next = node` with a
  release store, then advances `tail`.
- `dequeue` locks **only** `head_lock`, loads `head->next` with an acquire
  load, copies the value, advances `head` to the dequeued node and frees the
  old dummy.

`tail` is deliberately **not** updated by dequeue. When the queue empties,
`head` and `tail` refer to the same dummy node. This is what allows the two
operations to use disjoint locks: there is no state transition requiring both
locks simultaneously.

### C11 memory-model detail

`next` is `_Atomic(node *)`. An enqueuer (holding `tail_lock`) and a dequeuer
(holding `head_lock`) can access the dummy node's `next` at the same time, so a
plain pointer would be a data race. The release store / acquire load pair both
avoids the race and publishes `node->value`. Freeing the old dummy is safe:
once `head->next` is non-NULL, `tail` can no longer point to that old dummy.

### Validation

`tests/test_two_lock_queue.c` runs the shared FIFO and concurrent-integrity
helpers, then performs a **preliminary** contention probe comparing the
single-lock mutex queue with the two-lock queue at 1, 2, 4 and 8 threads. The
probe is a single untimed-instrumentation-free run per point and is recorded
only to demonstrate measurement variability; it is not benchmark data and no
performance conclusion is drawn from it. Five consecutive runs produced, for
example, 8-thread rates between roughly 2.8M and 3.0M ops/s for the mutex
queue and 4.1M to 4.5M ops/s for the two-lock queue, while 1-thread results
varied between roughly 20.9M and 23.6M ops/s across implementations. Threads
were not pinned, and the host uses heterogeneous cores, so these numbers must
not be interpreted as a controlled comparison. Phase 7/8 supplies the real
methodology.
