# AstraQueue Architecture Audit

## Scope and method

Audit of the repository at the current `main` checkout. Source and build files were inspected read-only. No source-code changes were made. The repository is currently labeled AstraQueue 3.0, but the audit request names it AstraQueue 2.0.

## Repository-level structure

- `CMakeLists.txt`: C++20 library and executable targets, CTest registration, and sanitizer options.
- `include/`: Public headers for tasks, priority queues, pools, scheduler, metrics, and logging.
- `src/`: Pool and scheduler implementations, metrics, and logger.
- `tests/`: Dependency-free single executable with scheduler, pool, priority, concurrency, shutdown, work-stealing, aging/deadline, and stress tests.
- `benchmarks/`: End-to-end scheduler benchmark and generated CSV/Markdown results.
- `examples/`: Demo, priority example, and placeholder benchmark example.
- `docs/`: Architecture and validation documentation.
- `.github/`: No workflow directory or workflow files are present in this checkout.

## Component map

```text
Caller
  |
  v
TaskScheduler
  - allocates task ID and metadata
  - stores cancellation flag
  - wraps function in TaskScheduler wrapper
  - submits wrapper to selected pool
  - exposes future and task metadata
  |
  +--> ThreadPool (centralized)
  |      - one priority-queue protected by queueMutex_
  |      - workers share condition variable and queue
  |
  +--> WorkStealingThreadPool
         - one LocalQueue per worker
         - round-robin submission
         - local pop, then victim stealing

Task wrapper -> packaged_task -> std::future
Task metadata + atomics -> MetricsSnapshot
```

## TaskScheduler lifecycle

`TaskScheduler` creates an ID, records PENDING metadata under `tasksMutex_`, creates a shared cancellation atomic under `cancellationsMutex_`, wraps the callable, and submits it to one of two pool variants. Submission success increments scheduler metrics. If pool submission throws, scheduler metadata and cancellation entries are removed. Pooled exceptions are stored in a `std::packaged_task` and observed through the caller's future.

### Wrapper lifecycle

1. Record start time and waiting time.
2. Acquire `tasksMutex_` and verify the task still exists and is not cancelled.
3. Transition PENDING to RUNNING.
4. Increment running-task metrics.
5. Reject if the deadline has already passed; otherwise execute the callable.
6. On normal completion mark COMPLETED and update metrics.
7. On exception mark FAILED and update metrics, then rethrow into `packaged_task`.

Relevant code: [TaskScheduler.h](include/TaskScheduler.h:63), [TaskScheduler.h](include/TaskScheduler.h:80), [TaskScheduler.cpp](src/TaskScheduler.cpp:64).

## Centralized scheduling

`ThreadPool` owns a fixed vector of worker threads. Submission creates a shared `packaged_task`, locks `queueMutex_`, verifies acceptance again under the lock, and pushes a `WorkItem` into a three-level `TaskQueue`. One worker notification is sent per submission.

Every worker loops on the same condition variable. It acquires `queueMutex_`, waits for stop or available work, and calls `TaskQueue::popAged`. It executes the callable outside the queue mutex, preventing task execution from holding scheduling state.

Relevant code: [ThreadPool.h](include/ThreadPool.h:31), [ThreadPool.cpp](src/ThreadPool.cpp:41), [TaskQueue.h](include/TaskQueue.h:37).

The centralized design is portable and simple, but all submissions and pops contend on one mutex and every wake uses a shared condition variable.

## Work-stealing implementation

`WorkStealingThreadPool` creates one `LocalQueue` and worker thread per worker count. Submission increments `nextWorker_` and round-robin assigns work to a local queue under `lifecycleMutex_` and that queue's mutex.

A worker first pops and ages its local queue. If empty, it scans victims and steals the first eligible task by priority/aging rank. It operates under the victim queue mutex and does not hold the `lifecycleMutex_` while executing a task.

Relevant code: [WorkStealingThreadPool.h](include/WorkStealingThreadPool.h:29), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:25), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:53).

The implementation is a mutex-based work-stealing approximation. Its strengths are isolated queue locks and understandable victim scanning. Its weaknesses are a global condition variable, round-robin submission, and one-item-per-`steal` call.

## Priority queues and aging

All real-time scheduling uses three deques indexed HIGH, MEDIUM, and LOW. FIFO is maintained for each original priority through `deque::front` and `push_back`.

Aging is checked only when a task is popped:

- MEDIUM becomes HIGH after one threshold.
- LOW becomes MEDIUM after one threshold.
- LOW becomes HIGH after two thresholds.

Aged selection uses an effective rank loop, preserving strict effective priority over original FIFO scan order.

Relevant code: [TaskQueue.h](include/TaskQueue.h:37), [ThreadPool.cpp](src/ThreadPool.cpp:50), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:25), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:53).

## Deadlines

A deadline is an absolute `steady_clock` time point. The task wrapper checks it immediately before invoking the caller's function. Missed deadlines increment a metric, mark the task FAILED, and throw `TaskDeadlineExceededException` through the future.

Deadlines do not interrupt an already-running callable. They are therefore practical pre-start deadlines, not hard real-time deadlines.

Relevant code: [Task.h](include/Task.h:23), [TaskScheduler.h](include/TaskScheduler.h:44), [TaskScheduler.h](include/TaskScheduler.h:96).

## Cancellation

Only PENDING tasks can be cancelled. `cancelTask` first checks task metadata, transitions it to CANCELLED, timestamps completion, increments cancellation metrics, and sets a shared atomic cancellation flag.

The wrapper rechecks both the atomic and status before transition to RUNNING and before invoking the callable. Once RUNNING, cancellation returns false and cannot interrupt caller code.

Relevant code: [TaskScheduler.cpp](src/TaskScheduler.cpp:26), [TaskScheduler.h](include/TaskScheduler.h:80).

## Futures and exception propagation

Each pool submission wraps the callable in `std::packaged_task<Result()>` behind `shared_ptr`. The caller receives one `std::future`. Callable exceptions are retained by `packaged_task` and surfaced by `future::get`. Worker-loop exception guards are secondary because the packaged task normally captures exceptions.

Relevant code: [ThreadPool.h](include/ThreadPool.h:39), [WorkStealingThreadPool.h](include/WorkStealingThreadPool.h:33), [TaskScheduler.h](include/TaskScheduler.h:80).

## Shutdown lifecycle

`ThreadPool` and `WorkStealingThreadPool` have separate lifecycle and shutdown mutexes, acceptance/stopping atomics, condition variables, and RAII destructors.

- Graceful shutdown: accepting false, stopping true, existing queue work remains available, workers drain, and threads join.
- Direct pool immediate shutdown: accepting false, stopping true, queued work is cleared, workers wake, remaining running tasks finish, and threads join.
- `TaskScheduler` immediate shutdown: marks PENDING scheduler entries CANCELLED, sets their cancellation atomics, then performs graceful pool shutdown so wrappers observe cancellation rather than direct-pool queue clearing.
- Repeated calls can join already-joined threads without action because `joinable()` is checked under a shutdown mutex.

Relevant code: [ThreadPool.cpp](src/ThreadPool.cpp:21), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:105), [TaskScheduler.cpp](src/TaskScheduler.cpp:77).

## Synchronization and ownership

- Centralized queue ownership: `TaskQueue<WorkItem>` protected by `queueMutex_`.
- Work-stealing ownership: each `LocalQueue` owns its three deques and mutex; `pendingTasks_` is atomically accounted.
- Scheduler metadata: `tasksMutex_` protects `TaskInfo` and status transitions.
- Cancellation: separate `cancellationsMutex_` plus shared `std::atomic<bool>` per task.
- Shutdown: separate pool/scheduler shutdown mutexes serialize joining and scheduler shutdown.
- Futures: `shared_ptr<packaged_task>` keeps callable state alive in the queue; caller owns only future and metadata ID.
- Destruction: pool vectors own threads and queues; `unique_ptr` owns work-stealing queues; scheduler owns pool variant.

Lock ordering is mostly consistent, but public lifecycle operations require stronger self-call and direct-pool wait contracts as detailed in the bug report.

## CMake and sanitizer structure

CMake requires C++20 and defines an interface library carrying warning, standard, ASan, UBSan, or TSan options. Relevant targets link the library and receive target options through interface propagation.

- TSan is mutually exclusive with ASan/UBSan.
- TSan is accepted only for GCC/Clang on Linux.
- UBSan is rejected on MSVC.
- MSVC ASan uses `/fsanitize=address` and `/INCREMENTAL:NO`.
- GCC/Clang sanitizers use compile and link flags and `-fno-omit-frame-pointer`.

Relevant code: [CMakeLists.txt](CMakeLists.txt:14), [CMakeLists.txt](CMakeLists.txt:26), [CMakeLists.txt](CMakeLists.txt:56).

## Benchmark structure

The benchmark measures CPU-heavy and submission-heavy workloads, runs warm-up and measured repetitions, calculates median/mean/min/max, compares centralized and work-stealing pools, and writes CSV/Markdown. The direct single-thread run is used as the speedup baseline.

Relevant code: [benchmark.cpp](benchmarks/benchmark.cpp:58), [benchmark.cpp](benchmarks/benchmark.cpp:91), [benchmark.cpp](benchmarks/benchmark.cpp:119).

## Audit conclusion

The repository implements the advertised architecture and the core implementation is generally race-safe under normal use. The highest-priority remaining risks are public API misuse (`wait` called before shutdown, shutdown called by a worker), direct-pool immediate-future semantics, unbounded task metadata/cancellation retention, invalid priority enum values, and incomplete CI/race coverage.
