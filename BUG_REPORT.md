# AstraQueue Read-Only Bug Report

Severity definitions: **Critical** = memory corruption/security or crash; **High** = likely deadlock/crash/data corruption under supported public use; **Medium** = API reliability or resource issue; **Low** = correctness/coverage/documentation issue.

## BUG-001 — Invalid priority enum values cause out-of-bounds array access

- **Severity:** High
- **Files/lines:** [Task.h](include/Task.h:11), [ThreadPool.h](include/ThreadPool.h:46), [TaskQueue.h](include/TaskQueue.h:82), [WorkStealingThreadPool.h](include/WorkStealingThreadPool.h:42)
- **Problem:** Public APIs accept `TaskPriority`, but no range validation prevents `static_cast<TaskPriority>(N)` or other invalid values. `priorityIndex` indexes `std::array` directly, and work stealing indexes a second array with the same cast.
- **Evidence:** `priorityIndex(priority)` returns `static_cast<size_t>(priority)` without checking `< 3`; `queues_[worker]->tasks[static_cast<size_t>(priority)]` likewise has no check.
- **Impact:** Undefined behavior and memory corruption if the invalid enum enters either scheduling path.
- **Recommended fix:** Validate at the public submission boundary, throw `invalid_argument` for invalid values, and optionally make `toString` or enum conversion centralized.

## BUG-002 — Calling `wait()` before graceful shutdown blocks forever

- **Severity:** High
- **Files/lines:** [ThreadPool.cpp](src/ThreadPool.cpp:32), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:122)
- **Problem:** `wait()` joins worker threads but neither pool implementation starts shutdown before joining. Workers do not exit until `stopping_` becomes true.
- **Evidence:** `wait()` loops over `join()`. Neither implementation first calls `shutdown(false)`. Worker loops wait indefinitely unless stop is set.
- **Impact:** The public method can permanently block the caller if used as a standalone wait operation.
- **Recommended fix:** Define `wait()` explicitly as “join after shutdown” or make it wait for queued/running work without joining; preferably add `shutdownAndWait` and make `wait()` non-joining/drain-only.

## BUG-003 — Pool or scheduler shutdown/wait called from a worker is self-joining

- **Severity:** High
- **Files/lines:** [TaskScheduler.cpp](src/TaskScheduler.cpp:77), [ThreadPool.cpp](src/ThreadPool.cpp:21), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:105)
- **Problem:** A callable can call scheduler/pool `shutdown()` or `wait()`. Shutdown eventually joins all worker threads, including the calling thread.
- **Evidence:** Pool `shutdown()` calls `wait()`; `wait()` calls `std::thread::join()` for every joinable worker. No detection of `std::this_thread::get_id()` exists.
- **Impact:** Calling `shutdown()` or `wait()` from a task can deadlock or throw `resource_deadlock_would_block`/`system_error` depending on implementation, and it can bypass wrapper exception handling semantics.
- **Recommended fix:** Detect worker-thread context and reject or schedule shutdown asynchronously; never call `join()` on the current thread. Document that shutdown should be caller-thread initiated.

## BUG-004 — Direct-pool immediate shutdown breaks queued futures instead of cancelling them

- **Severity:** Medium
- **Files/lines:** [ThreadPool.cpp](src/ThreadPool.cpp:21), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:105), [ThreadPool.h](include/ThreadPool.h:39), [WorkStealingThreadPool.h](include/WorkStealingThreadPool.h:33)
- **Problem:** Direct pool immediate shutdown clears `WorkItem` objects containing shared packaged tasks. There is no pool-level cancellation wrapper or promised exception on queue removal.
- **Evidence:** `queue_.clear()` / local `deq.clear()` destroys packaged-task/shared-state wrappers. Scheduler immediate shutdown avoids this by marking metadata and draining wrappers, but direct pool APIs do not.
- **Impact:** `std::future::get()` reports a broken promise rather than a documented framework cancellation outcome.
- **Recommended fix:** Store a framework-specific wrapper or task object for direct-pool cancellation, and set a cancellation exception in the packaged task before removal.

## BUG-005 — Task metadata and cancellation maps are never pruned

- **Severity:** Medium
- **Files/lines:** [TaskScheduler.h](include/TaskScheduler.h:144), [TaskScheduler.h](include/TaskScheduler.h:145), [TaskScheduler.cpp](src/TaskScheduler.cpp:64)
- **Problem:** `finishTask` updates metadata but never erases it or its corresponding cancellation shared pointer. Every submitted task remains in two maps for the scheduler lifetime.
- **Evidence:** `tasks_` and `cancellations_` are only erased in pool-submission failure; no normal-completion or normal-cancellation cleanup occurs.
- **Impact:** Long-running schedulers accumulate memory and ID lookups; cancellation map entries grow with every task.
- **Recommended fix:** Add configurable metadata retention and erase cancellation state after completion/cancellation while preserving metadata until explicitly expired. Provide safe cleanup behind metadata/cancellation mutexes.

## BUG-006 — `Metrics::reset()` can race snapshot/reset access to `startedAt_`

- **Severity:** Medium
- **Files/lines:** [Metrics.h](include/Metrics.h:35), [Metrics.cpp](src/Metrics.cpp:68), [Metrics.cpp](src/Metrics.cpp:46)
- **Problem:** `reset()` rewrites `startedAt_` while `snapshot()` reads it.
- **Evidence:** Although counters are atomics, `startedAt_` is a plain steady-clock time point and has no mutex/atomic synchronization. It is public via `Metrics::reset()`.
- **Impact:** Concurrent `reset()` and `snapshot()` can cause a C++ data race and undefined behavior.
- **Recommended fix:** Remove the public unsynchronized reset API or guard reset/snapshot with a mutex. Add a reset operation to the scheduler API only if needed.

## BUG-007 — Metrics snapshot is based on multiple unsynchronized relaxed counter loads

- **Severity:** Low
- **Files/lines:** [Metrics.cpp](src/Metrics.cpp:35), [Metrics.cpp](src/Metrics.cpp:51)
- **Problem:** A snapshot reads submitted, completed, failed, cancelled, running, and time counters separately with relaxed atomics.
- **Evidence:** Counters are updated by different functions and loaded in multiple statements.
- **Impact:** Snapshot values are logically mixed across instants and can under-report or over-report pending/running work at a transition boundary. It does not introduce a race or UB, but may mislead monitoring.
- **Recommended fix:** Document that snapshots are point-estimate/approximate, or add sequence counters to publish a coherent snapshot.

## BUG-008 — Running deadline status is not enforced after callable execution begins

- **Severity:** Medium
- **Files/lines:** [TaskScheduler.h](include/TaskScheduler.h:96), [TaskScheduler.h](include/TaskScheduler.h:101)
- **Problem:** The deadline is checked once immediately before invoking the callable. A function that starts before the deadline but exceeds it later continues to run.
- **Evidence:** No timer thread or cooperative deadline flag is checked from inside the user callable.
- **Impact:** Deadlines do not guarantee completion time and the returned task remains RUNNING until the callable ends.
- **Recommended fix:** Clearly document pre-start-only semantics or add cooperative deadline checks/API for callables and interruptible executors. Do not claim hard real-time enforcement.

## BUG-009 — Task ID wraparound is not detected

- **Severity:** Low
- **Files/lines:** [TaskScheduler.h](include/TaskScheduler.h:66), [TaskScheduler.h](include/TaskScheduler.h:147)
- **Problem:** `nextTaskId_` is a relaxed `uint64_t` atomic and `fetch_add` wraparound follows unsigned arithmetic without uniqueness-range checking.
- **Evidence:** No compare or exhaustion guard exists around `fetch_add(1)`.
- **Impact:** After 2^64 submissions, task IDs can collide with retained metadata and cancellation entries.
- **Recommended fix:** Detect wrapping or generation rollover, stop submission near exhaustion, or use a larger/non-reused ID scheme.

## BUG-010 — Task deadline sentinel may collide with a valid zero time point

- **Severity:** Low
- **Files/lines:** [TaskScheduler.h](include/TaskScheduler.h:41), [TaskScheduler.h](include/TaskScheduler.h:97)
- **Problem:** “No deadline” is represented by `Timestamp{}` and detected by `time_since_epoch().count() != 0`.
- **Evidence:** A caller could submit a deadline exactly equal to the steady-clock epoch, but it will be interpreted as no deadline.
- **Impact:** Edge-case API ambiguity for a deadline constructed from a custom or unusual steady-clock epoch value.
- **Recommended fix:** Use an explicit `optional<Timestamp>` or boolean instead of sentinel time value.

## BUG-011 — Negative or huge aging thresholds are not validated

- **Severity:** Low
- **Files/lines:** [ThreadPool.h](include/ThreadPool.h:24), [WorkStealingThreadPool.h](include/WorkStealingThreadPool.h:22), [TaskQueue.h](include/TaskQueue.h:37)
- **Problem:** Public constructors accept arbitrary nanosecond durations. Negative thresholds promote immediately; threshold multiplied by two can overflow a signed duration representation for very large values.
- **Evidence:** No validation of `agingThreshold` before assignment or arithmetic.
- **Impact:** Immediate aging or signed overflow/incorrect ranking for malformed configuration.
- **Recommended fix:** Reject negative thresholds and enforce a platform-safe maximum or saturating promotion calculation.

## BUG-012 — Benchmark speedup and efficiency definitions may be easy to misinterpret

- **Severity:** Medium
- **Files/lines:** [benchmark.cpp](benchmarks/benchmark.cpp:91), [benchmark.cpp](benchmarks/benchmark.cpp:99), [benchmark.cpp](benchmarks/benchmark.cpp:120)
- **Problem:** Speedup uses the direct single-thread `cpuWork` loop as baseline, while efficiency divides scheduler speedup by worker count. It does not use a “1-scheduler-worker” baseline for traditional parallel scaling.
- **Evidence:** `baseline` is `singleMedian`; `runSingleThread` does not use a scheduler. README calls it direct single-thread reference.
- **Impact:** The metric is valid as direct-implementation comparison but can be misclassified as scheduler strong scaling.
- **Recommended fix:** Label columns explicitly “speedup_vs_direct_loop” and add “speedup_vs_one_worker_scheduler” if needed.

## BUG-013 — Benchmark result files depend on the process working directory

- **Severity:** Low
- **Files/lines:** [benchmark.cpp](benchmarks/benchmark.cpp:150), [benchmark.cpp](benchmarks/benchmark.cpp:159)
- **Problem:** Files are always opened under `benchmarks/results` relative to the current working directory.
- **Evidence:** Executing from build directory or another location does not resolve to the repository-root benchmarks directory.
- **Impact:** Benchmark output may be written outside the repository or fail when nested directories are absent.
- **Recommended fix:** Accept an output directory CLI option or anchor output to the executable/source-provided location.

## BUG-014 — Single test executable provides low diagnostic isolation

- **Severity:** Low
- **Files/lines:** [CMakeLists.txt](CMakeLists.txt:79), [tests/test_threadpool.cpp](tests/test_threadpool.cpp:20)
- **Problem:** CMake registers one test entry and failures are summarized by a global counter; individual test functions are not CTest test cases.
- **Evidence:** `AstraQueueTests` is the only test target; test functions share `failures`.
- **Impact:** A failing function is not individually selectable, repeatable, or separately runnable from CTest.
- **Recommended fix:** Split or register test cases, or add a test CLI filter and multiple CTest entries.

## BUG-015 — No GitHub workflow validates builds or sanitizers automatically

- **Severity:** Medium
- **Files/lines:** Repository scope: `.github/` absent
- **Problem:** The repository has no CI workflow files for MSVC/GCC/Clang, CMake builds, CTest, sanitizers, or benchmarks.
- **Evidence:** No `.github/workflows/*.yml` files exist in the checkout.
- **Impact:** Supported configurations can regress without automatic validation and sanitizer options can remain untested.
- **Recommended fix:** Add CI matrices for MSVC and Linux GCC/Clang; run normal tests and separate ASan/UBSan/TSan jobs.

## BUG-016 — `AstraQueue 3.0` title conflicts with requested release/audit target

- **Severity:** Low
- **Files/lines:** [README.md](README.md:1), [CMakeLists.txt](CMakeLists.txt:2), [benchmark.cpp](benchmarks/benchmark.cpp:106)
- **Problem:** The repository content has been upgraded to `AstraQueue 3.0`, while the audit request says inspect “AstraQueue 2.0.”
- **Evidence:** Repository title, CMake project version, and benchmark labels are 3.0.
- **Impact:** Reported behavior applies to the current checkout, not the older 2.0 commit; versioning and archive links should be explicit.
- **Recommended fix:** Preserve 3.0, document migration changes, and tag/branch 2.0 if older source must remain accessible.
