# AstraQueue 3.0 Baseline Report

Created before source modifications.

## Repository baseline

- Repository: AstraQueue 2.0
- Baseline commit: `dd732e2`
- Baseline platform: Windows 11-style environment, MSVC 19.44.35230, Visual Studio 17 2022 generator, x64
- CMake baseline: project version 1.0.0 despite the AstraQueue 2.0 name
- Baseline build result: Debug and Release builds passed
- Baseline CTest result: 1/1 passed in both Debug and Release
- Baseline repeated stress result: 20/20 `astraqueue_tests` executions passed

## Verified feature implementation

- C++20 fixed worker pools use `std::thread`.
- `TaskQueue` provides HIGH, MEDIUM, and LOW deques with FIFO within each priority.
- Centralized scheduling is implemented in `ThreadPool`.
- Work stealing is implemented with per-worker local queues and victim scanning.
- `TaskScheduler` wraps callables in `std::packaged_task` and returns typed futures.
- Exceptions are propagated through futures.
- PENDING tasks can be cancelled and running tasks cannot be interrupted cooperatively.
- Priority aging promotes waiting MEDIUM and LOW tasks.
- Deadlines are checked immediately before a task callable starts.
- Metrics expose submitted, completed, failed, cancelled, pending, active workers, execution time, and throughput snapshots.
- Graceful/immediate shutdown and repeated shutdown calls are present.
- RAII destructors attempt shutdown.

## Baseline defects and gaps

1. CMake sanitizer options are added with broad directory-level compile/link options after target creation. This can miss target-specific guarantees and allows incompatible options to be enabled together.
2. The CMake project reports version 1.0.0 rather than 2.0.0.
3. MSVC AddressSanitizer configuration enables `/fsanitize=address` globally but does not apply an equivalent explicit target-specific link setup to every executable target.
4. TSan is not supported on MSVC and is not isolated from incompatible ASan/UBSan selections.
5. Immediate shutdown of queued work can leave futures with broken-promise semantics rather than a framework cancellation/deadline exception.
6. `TaskScheduler::shutdown(true)` and pool `shutdown(true)` mark/clear work in separate layers; metadata cancellation and queued-future cancellation are not one atomic public transition.
7. Work-stealing `pendingTaskCount` is decremented only by local pop and steal pop, but immediate-clear and shutdown accounting should be covered with more direct tests.
8. Work-stealing stealing does not apply the aging threshold before a victim item is moved to a worker.
9. The benchmark is implemented, but baseline documentation and benchmark infrastructure require deterministic repeatability and clearly labeled historical data.
10. The test suite is dependency-free but uses a single executable and a global failure counter; more targeted regressions are useful for lifecycle races.

## Baseline conclusion

The repository builds and its existing tests pass, but production-hardening work is needed in CMake/sanitizer configuration, cancellation and shutdown semantics, work-stealing accounting, target coverage, API documentation, and verification reporting.
