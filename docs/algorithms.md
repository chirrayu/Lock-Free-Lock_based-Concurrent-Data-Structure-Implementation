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
runs of the concurrent test. The formal timing harness and its experiment
matrix are documented in [methodology.md](methodology.md).

### Known limitations

- Spinlocks can starve threads and can waste CPU when oversubscribed; this is
  a measurement question for Phase 7/8, not an assumption.
- The queue/stack logic is identical across lock kinds, so any difference
  later comes from the lock, not from the structure.
- Lock-free variants of the queue and stack are added in Phase 4.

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
not be interpreted as a controlled comparison. The controlled methodology and
data-validation rules are in [methodology.md](methodology.md).

## Phase 4 — lock-free stacks and queues

### Variants

`include/lock_free.h` exposes eight configurations, all using the same queue
and stack adapters as the lock-based phases:

| Structure | Reclamation | Pointer representation |
|---|---|---|
| `treiber-deferred` | deferred until destroy | untagged `_Atomic(void *)` |
| `treiber-hp` | hazard pointers | untagged `_Atomic(void *)` |
| `tagged-treiber` | deferred until destroy | packed 64-bit pointer + 16-bit tag |
| `tagged-treiber-hp` | hazard pointers | packed 64-bit pointer + 16-bit tag |
| `ms-deferred` | deferred until destroy | untagged `_Atomic(void *)` |
| `ms-hp` | hazard pointers | untagged `_Atomic(void *)` |
| `tagged-ms` | deferred until destroy | packed 64-bit pointer + 16-bit tag |
| `tagged-ms-hp` | hazard pointers | packed 64-bit pointer + 16-bit tag |

The plain **Treiber stack** publishes a fully initialized node with a
release CAS; `pop` uses an acquiring CAS to advance `top` and then reads the
removed node. The plain **Michael-Scott queue** keeps a dummy head and uses the
standard two-step enqueue (link node, then swing tail) and one-step dequeue
(swing head, then read `next->value`).

### Hazard pointers

`src/memory/hazard.c` implements a per-structure hazard domain:

- 64 thread slots, each with 2 hazard records (`LF_HP_MAX_THREADS`,
  `LF_HP_PER_THREAD`).
- A thread publishes a candidate node with a sequentially consistent store,
  re-reads the source pointer, and only then dereferences it. This is the
  publish-then-validate rule that prevents use-after-free.
- Retired nodes are stored on an intrusive list whose first field is
  `retire_next`; no wrapper allocation is needed. A scan at
  `LF_HP_RETIRE_LIMIT` frees only nodes absent from every hazard record.
- Slot claims use a per-thread nonzero token, not a boolean. If a domain is
  destroyed and a new one happens to reuse the same address, a stale
  thread-local entry cannot inherit another thread's slot claim.
- Domains are per data structure, so destroying one queue cannot free nodes
  belonging to another.

The non-hazard variants use the same retire lists but never scan; memory is
reclaimed only when the structure is destroyed. This is intentionally simple
and correct, but has unbounded peak memory. It is included to isolate the cost
of reclamation in later benchmarks.

### Tagged pointers and the 128-bit gate

This host reports `__atomic_always_lock_free(16, 0) == 0` and
`lf_atomic_128_is_lock_free() == 0`, even with `-mcx16`. The tagged variants
therefore pack a 48-bit address and a 16-bit tag into one 64-bit word
(`src/memory/tagged.c`). Addresses outside the 48-bit mask return
`LF_UNSUPPORTED` instead of silently falling back to a library lock. The tag
increments on publication and is incremented again by consumers; it detects
stale pointers for up to 65,536 updates, but it wraps, so it is **not** a
permanent ABA proof. Hazard-pointer variants additionally prevent immediate
address reuse. No 128-bit CAS path is implemented or claimed.

### Validation

`tests/test_lock_free.c` checks every variant with:

1. Sequential LIFO/FIFO order, `LF_EMPTY`, and `LF_INVALID`.
2. 8 threads inserting 5,000 unique values each, followed by 8 threads
   removing them; an atomic bitmap detects loss, duplication or bad values.
3. A **mixed** workload with 16 threads, each pushing 2,000 unique values and
   then removing 2,000 values while other threads are still pushing. This is
   the test that exercises hazard publication, retirement, and ABA-sensitive
   paths with overlapping allocation and reclamation. The final structure must
   be empty and every value must be removed exactly once.

Observed result: 8/8 configurations PASS with zero compiler warnings, plus 10
repeated runs of the entire suite and 10 additional repeated runs of the
lock-free suite. This is correctness evidence on the Windows/MSYS2 development
host, not a proof of linearizability. ThreadSanitizer, `perf`, and Linux CPU
pinning are unavailable here; those checks remain for a documented Linux host.
No throughput or scalability claim is made in this phase.
