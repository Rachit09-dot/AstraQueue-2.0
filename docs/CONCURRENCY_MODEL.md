# Concurrency Model

## Task ownership

Callables are captured and wrapped in shared packaged-task ownership. Worker threads never own caller lifetime state directly. Task metadata is stored under `tasksMutex_`, cancellation state under `cancellationsMutex_`, and metrics use relaxed atomics for counters.

## Centralized pool

One priority queue is protected by `queueMutex_`. Every worker waits on the same condition variable and pops under the queue mutex. This minimizes scheduling complexity but concentrates lock contention.

## Work-stealing pool

Each worker owns a four-state structure containing three priority deques. Submission round-robin distributes tasks among local queues. A worker first pops from its own queue, then scans victim queues oldest-first and steals under that victim's mutex. A shared condition variable prevents busy waiting.

## Priority and aging

HIGH normally precedes MEDIUM, then LOW. MEDIUM tasks age to HIGH after the configured threshold; LOW tasks age to MEDIUM first and then HIGH. Aging prevents indefinite starvation while preserving FIFO behavior inside a queue.

## Cancellation transitions

Only PENDING tasks may cancel. `cancelTask` changes PENDING to CANCELLED atomically with respect to worker state locking. A task whose wrapper has acquired task metadata and changed state to RUNNING cannot be cancelled. Running cancellation cannot interrupt user code.

## Shutdown

Graceful shutdown prevents submissions, wakes workers, and drains accepted work. Scheduler-level immediate shutdown prevents submissions, marks PENDING entries CANCELLED, and drains cancellation-aware wrappers so queued futures receive `TaskCancelledException` rather than broken-promise failures. Direct pool immediate shutdown clears queued work. Repeated/concurrent shutdown calls are serialized by shutdown mutexes.

## Memory and exception safety

Futures preserve result/exception delivery. Metrics additionally distinguish running work from queued work and count deadline misses. Worker wrappers catch only at their outer lifecycle boundary. RAII joins threads and no detached threads are used.
