# Thread Pool — Technical Documentation

Audience: an engineer preparing for a code review or pair programming session on the thread
pool sub-project. Assumes familiarity with C++17 and POSIX threading primitives.

---

## Design rationale

### Why work-stealing over a single shared queue

A single-mutex shared queue has a fixed contention cost: every `push` and every `pop`
acquires the same lock. With N worker threads all competing on one mutex, throughput
saturates as N grows because threads spend an increasing fraction of their time waiting
rather than executing.

Work-stealing reduces this by giving each thread a private deque. In the common case —
tasks are roughly evenly distributed — each thread operates on its own deque with no
contention at all. Stealing only happens when a thread runs out of local work. If the
steal rate is low (e.g. 1 steal per 1000 executions), the per-task contention cost is
proportionally low.

Steal direction matters. A worker pops from the *back* of its own deque (LIFO), because
the most recently submitted task is most likely to be hot in the CPU cache from the
submitting thread. Stealing takes from the *front* (FIFO), because the oldest task is
least likely to be cache-hot on anyone — so giving it to a new thread costs nothing
extra, and taking the oldest task maximises fairness across the queue depth.

### Why a global queue at all

A round-robin submitter distributes tasks across local queues. The global queue exists as
a fallback for any future codepath where a submitter cannot determine a target thread (e.g.
tasks submitted from a thread outside the pool). In the current implementation it is not
used during submission — workers check it as step 2 in their loop in case it ever has
content.

---

## Worker state machine

```
             pool constructed
                    │
                    ▼
             ┌─────────────┐
        ┌───►│   SLEEPING   │◄─────────────────────────────────┐
        │    └──────┬──────┘                                   │
        │           │  queued_ > 0  or  stop_                  │
        │           ▼                                          │
        │    ┌─────────────┐                                   │
        │    │   CHECK      │  lock local_mutexes_[id]         │
        │    │   LOCAL      │  pop back of local_queues_[id]   │
        │    └──────┬──────┘                                   │
        │           │                                          │
        │    empty? │  task found?                             │
        │           │       └──────────────────────────────► ─┐│
        │           ▼                                         ││
        │    ┌─────────────┐                                  ││
        │    │   CHECK      │  lock global_mutex_              ││
        │    │   GLOBAL     │  pop front of global_queue_     ││
        │    └──────┬──────┘                                  ││
        │           │                                         ││
        │    empty? │  task found?                            ││
        │           │       └─────────────────────────────► ─┤│
        │           ▼                                         ││
        │    ┌─────────────┐                                  ││
        │    │    STEAL     │  iterate peers, lock each       ││
        │    │              │  pop front of their queue        ││
        │    └──────┬──────┘                                  ││
        │           │                                         ││
        │    none?  │  task stolen?                           ││
        │       │   │       └────────────────────────────── ─┤│
        │       │   └─── (unreachable: try_steal returns      ││
        │       │          false only when all empty)         ││
        │       ▼                                             ││
        └──── SLEEP                                          ││
              (cv_.wait)                                     ││
                                                             ▼▼
                                                    ┌─────────────┐
                                                    │  EXECUTING   │
                                                    │  task()      │  ← no lock held
                                                    └──────┬──────┘
                                                           │
                                             ◄─────────────┘  (loop)

  stop_ && queued_ == 0 → thread returns (pool joins it)
```

---

## Synchronization inventory

| Primitive | Protects | Acquired by | Max hold duration |
|---|---|---|---|
| `local_mutexes_[i]` | `local_queues_[i]` (the per-thread deque) | `submit()` (push\_back), `worker_loop` step 1 (pop\_back), `try_steal()` (pop\_front) | One deque push or pop — O(1) amortised |
| `global_mutex_` | `global_queue_` (std::queue), `stop_` store in `shutdown()`, `cv_` condition | `worker_loop` step 2 (pop), `worker_loop` step 4 (cv_.wait — releases while sleeping), `shutdown()` (store stop_) | One queue pop — O(1); cv_.wait releases the lock while blocked |
| `cv_` (condition\_variable) | Not a mutex; gates worker sleep | `cv_.notify_one()` in `submit()`, `cv_.notify_all()` in `shutdown()`, `cv_.wait()` in worker step 4 | Not held |

**`queued_` (std::atomic\<size_t\>)** — updated with `fetch_add(1, release)` after push and
`fetch_sub(1, relaxed)` after pop. The release ordering on increment pairs with the
acquire in the predicate (`queued_.load(acquire)`) to ensure the pushed task is visible
to the woken worker before the predicate returns true.

**Absence of double-locking** — `submit()` holds exactly one lock at a time: it acquires
`local_mutexes_[target]`, pushes, releases, then atomically increments `queued_` and
calls `notify_one`. It never holds two locks simultaneously, so there is no deadlock
risk from lock ordering.

---

## Future mechanics

`submit()` wraps the caller's callable in a `std::packaged_task<R()>`:

```cpp
auto task = std::make_shared<std::packaged_task<R()>>(
    std::bind(std::forward<F>(f), std::forward<Args>(args)...)
);
std::future<R> future = task->get_future();
```

`packaged_task` stores the callable and a shared state. `get_future()` returns a
`std::future` connected to that shared state. The lambda pushed onto the local queue
captures `task` by value (shared\_ptr, so the task stays alive until the worker runs it):

```cpp
local_queues_[target].push_back([task]() { (*task)(); });
```

When the worker executes `task()`, the return value is stored in the shared state.
`future.get()` in the caller unblocks and returns the value.

**Exception propagation** — if the callable throws, `packaged_task` catches the exception,
stores it in the shared state, and rethrows it when `future.get()` is called. The worker
thread itself does not see the exception; it continues to the next iteration of its loop
unaffected.

---

## Shutdown sequence

1. `shutdown()` acquires `global_mutex_`, stores `stop_ = true`, releases the lock.
2. `cv_.notify_all()` wakes every worker sleeping on the condition variable.
3. Each woken worker re-evaluates the predicate: `stop_ || queued_ > 0`. If `stop_` is
   true but `queued_ > 0`, the predicate is true — the worker proceeds to drain
   remaining tasks (steps 1–3 of the work loop) before checking `stop_` again.
4. Once a worker finds `stop_ && queued_ == 0` after waking, it returns.
5. `shutdown()` calls `join()` on each worker thread. `join()` blocks until the thread
   has returned. After all joins complete, `shutdown()` returns.

**Why `notify_all` is necessary** — workers that found no work and went to sleep are blocked
inside `cv_.wait()`. `stop_` becoming true does not automatically unblock them; only a
notification does. Without `notify_all`, workers would sleep indefinitely after the stop
flag is set, and `join()` would block forever.

**Why tasks are drained before exit** — `shutdown()` guarantees that every task that was
queued before `shutdown()` was called will be executed. This is tested explicitly in
`TEST_CASE("Shutdown drains remaining tasks")`.

---

## Test coverage

| Test case | Catch2 file | Invariant verified | Why it matters |
|---|---|---|---|
| Submit and retrieve a single result | `test_pool.cpp` | `future.get()` returns the exact value returned by the callable | Basic correctness of `packaged_task` + `future` wiring |
| All submitted tasks complete | `test_pool.cpp` | After `get()` on all 1000 futures, an atomic counter equals 1000 | No task is silently dropped by the queue or the work-stealing logic |
| Tasks execute concurrently | `test_pool.cpp` | Maximum observed in-flight concurrency across 8 tasks > 1 | Verifies that workers run in parallel, not sequentially |
| Shutdown drains remaining tasks | `test_pool.cpp` | After `shutdown()`, all 100 tasks (submitted before shutdown) have run | `join()` does not return until every queued task has executed |
| Futures return correct values under concurrent submission | `test_pool.cpp` | `futures[i].get() == i * i` for all 50 tasks | Future identity is preserved: future[i] corresponds to task i despite concurrent execution |
