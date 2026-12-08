# Architecture

## Submission

`TaskScheduler::submit` creates immutable task metadata, registers cancellation state, wraps the callable, and submits it to `ThreadPool::submit`. The callable is owned by a `std::packaged_task`, and a caller receives its future.

## Worker lifecycle

Workers block on a condition variable. On wake-up they pop the highest-priority nonempty queue and execute it. Exceptions from a callable are stored by `std::packaged_task` rather than escaping into the worker thread. Workers join during shutdown.

## AstraQueue 2.0 scheduling architectures

Centralized scheduling shares one mutex-protected priority queue. Work stealing creates one local queue per worker and lets idle workers scan victim queues. Submission round-robin distributes work while stealing spreads bursts that overload one worker.

## Priority ordering

Three deques represent HIGH, MEDIUM, and LOW priority. `pop` always scans HIGH to LOW and therefore preserves FIFO order within a priority. Sequence numbers are not separate because deque insertion order is the submission order inside the lock-protected queue.

## Synchronization

The pool mutex protects submission and stop state. The queue has its own mutex and condition-variable wakeups are used instead of polling. Task metadata and cancellation state have separate mutexes.

## Shutdown

Graceful shutdown stops acceptance, wakes workers, and lets queued work drain before joining. Immediate shutdown stops acceptance and clears queued work. A caller's future for cleared work will contain a broken-promise or cancellation exception depending on wrapper handling.

## Starvation mitigation

Production deployments can age tasks between queues, impose high-priority submission quotas, or enforce weighted priority scheduling. Such policies trade strict priority for bounded wait time.
