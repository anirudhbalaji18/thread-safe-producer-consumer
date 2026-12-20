# Architecture and synchronization

```text
 Producer 1 ─┐                         ┌─ Consumer 1
 Producer 2 ─┼──> Bounded FIFO Queue ──┼─ Consumer 2
 Producer 3 ─┤     (capacity = N)      ├─ Consumer 3
 Producer 4 ─┘                         └─ Consumer 4
```

The benchmark starts the consumer threads and producer threads. Producers obtain unique task IDs from an atomic counter and submit them to the bounded queue. Consumers remove tasks, run a small deterministic workload, and update atomic counters.

## Queue invariants

- `queue_.size() <= capacity_` at all times.
- All queue state (`queue_`, `closed_`, and `high_watermark_`) is read or modified while holding `mutex_`.
- A producer waits on `not_full_` until space is available or the queue is closed.
- A consumer waits on `not_empty_` until an item is available or the queue is closed.
- `close()` is idempotent, rejects new pushes, wakes all waiters, and preserves queued items for consumers to drain.
- `pop()` returns `false` only after the queue is both closed and empty.

## Shutdown sequence

1. Producers finish generating and submitting work.
2. The main thread joins all producers.
3. The main thread closes the queue.
4. Consumers drain remaining items; once empty, `pop()` returns `false`.
5. The main thread joins all consumers.

`std::unique_lock` and `std::lock_guard` provide RAII lock ownership: mutexes are released automatically on scope exit, including exception paths.
