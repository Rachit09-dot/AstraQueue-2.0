# AstraQueue 2.0 Codebase Audit

## Existing architecture

AstraQueue 1.x uses a fixed worker pool with a single mutex-protected, three-deque priority queue. `TaskScheduler` creates task metadata and returns typed futures. `Metrics` uses atomics. Shutdown is RAII-based and worker threads are joined.

## Working features

- C++20 MSVC build and portable CMake structure
- Fixed worker counts and hardware-concurrency default
- HIGH/MEDIUM/LOW priority queues with FIFO within each priority
- Future-based result delivery and exception propagation
- Cancellation before execution begins
- Immediate/graceful shutdown and repeated shutdown joining
- Atomic metrics and a dependency-free test executable
- Demo, benchmark, architecture, design, and performance documents

## Existing defects and weaknesses

1. All workers consume one shared queue, creating centralized lock contention.
2. Priority aging and deadlines are not implemented.
3. `TaskScheduler::submit` registers task metadata before pool submission succeeds. A submission rejected after shutdown could leave stale PENDING metadata.
4. Cancellation races: cancellation state and task status were updated under separate locks, allowing an inconsistent transition window.
5. Immediate shutdown leaves PENDING scheduler metadata unless the scheduler explicitly transitions those tasks to CANCELLED.
6. The benchmark has only one repetition and no median/CSV/report output.
7. Metrics do not expose waiting time or deadline misses.
8. The test suite is small and not GoogleTest-based, though it is a practical dependency-free fallback.
9. The demo has no architecture or CLI selection.
10. Work stealing and starvation prevention are absent.

## Proposed improvements

AstraQueue 2.0 adds a mutex-protected work-stealing pool with per-worker local queues, priority aging, architecture selection, stronger lifecycle accounting, stress tests, and a repeated benchmark. Centralized execution remains available for compatibility.

## Compatibility concerns

The public `ThreadPool` API and `TaskScheduler::submit` signatures remain source-compatible. Architecture selection is additive. No lock-free implementation is introduced because correctness is more valuable than unmeasured complexity.
