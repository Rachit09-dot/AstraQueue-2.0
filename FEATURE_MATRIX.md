# AstraQueue Feature Matrix

Audit status uses only implementation and test evidence in this checkout. “Documented” means README/docs make the claim; “Verified” means implementation plus test evidence exist.

| Feature | Status | Evidence | Notes / gaps |
|---|---|---|---|
| C++20 worker pool | Implemented / Verified | [CMakeLists.txt](CMakeLists.txt:4), [ThreadPool.cpp](src/ThreadPool.cpp:5) | Fixed or hardware-count worker pool. |
| Centralized scheduler | Implemented / Verified | [ThreadPool.h](include/ThreadPool.h:22), [ThreadPool.cpp](src/ThreadPool.cpp:41) | One shared mutex-protected queue. |
| Work-stealing scheduler | Implemented / Verified | [WorkStealingThreadPool.h](include/WorkStealingThreadPool.h:20), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:86) | Per-worker local deques, victim scan. Aging is duplicated in pop/steal. |
| Three priorities | Implemented / Verified | [Task.h](include/Task.h:11), [TaskQueue.h](include/TaskQueue.h:18) | HIGH/MEDIUM/LOW. Invalid enum values are not range checked. |
| FIFO within priority | Implemented / Verified | [TaskQueue.h](include/TaskQueue.h:18) | `deque::push_back` and `pop_front`. |
| Priority aging | Implemented / Verified | [TaskQueue.h](include/TaskQueue.h:37), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:25) | MEDIUM→HIGH and LOW→MEDIUM→HIGH after thresholds. |
| Pre-start cancellation | Implemented / Verified | [TaskScheduler.cpp](src/TaskScheduler.cpp:26), [test_scheduler.cpp](tests/test_scheduler.cpp:22) | Running tasks cannot be cancelled. |
| Immediate shutdown | Implemented / Verified | [TaskScheduler.cpp](src/TaskScheduler.cpp:77), [test_shutdown.cpp](tests/test_shutdown.cpp:25) | Scheduler metadata semantics are hardened; direct pool futures need formal semantics. |
| Graceful shutdown | Implemented / Verified | [ThreadPool.cpp](src/ThreadPool.cpp:21), [test_shutdown.cpp](tests/test_shutdown.cpp:14) | Queued work drains. |
| Repeated/concurrent shutdown | Implemented / Partially verified | [TaskScheduler.cpp](src/TaskScheduler.cpp:77), [test_stress_lifecycle.cpp](tests/test_stress_lifecycle.cpp:36) | Concurrent scheduler calls tested; direct pool concurrent calls not deeply tested. |
| RAII pool destruction | Implemented / Verified | [ThreadPool.cpp](src/ThreadPool.cpp:17), [WorkStealingThreadPool.cpp](src/WorkStealingThreadPool.cpp:23) | Destructor calls immediate shutdown. |
| Futures | Implemented / Verified | [ThreadPool.h](include/ThreadPool.h:31), [TaskScheduler.h](include/TaskScheduler.h:38) | Typed futures via `packaged_task`. |
| Void futures | Implemented / Verified | [TaskScheduler.h](include/TaskScheduler.h:101), [test_threadpool.cpp](tests/test_threadpool.cpp:27) | Void branches covered. |
| Exception propagation | Implemented / Verified | [TaskScheduler.h](include/TaskScheduler.h:111), [test_scheduler.cpp](tests/test_scheduler.cpp:16) | Exceptions stored in futures and worker isolation retained. |
| Absolute task deadlines | Implemented / Verified | [TaskScheduler.h](include/TaskScheduler.h:96), [test_aging_deadlines.cpp](tests/test_aging_deadlines.cpp:34) | Pre-start check only; no execution interruption. |
| Deadline metrics | Implemented / Verified | [Metrics.h](include/Metrics.h:22), [Metrics.cpp](src/Metrics.cpp:31) | Deadline miss counter exists. Test does not assert it. |
| Waiting-time metadata | Implemented / Verified | [TaskScheduler.h](include/TaskScheduler.h:86), [Task.h](include/Task.h:33) | Recorded on wrapper start. |
| Lifecycle task metadata | Implemented / Verified | [TaskScheduler.cpp](src/TaskScheduler.cpp:49), [TaskScheduler.h](include/TaskScheduler.h:144) | No automatic metadata pruning. |
| Thread-safe metrics | Implemented / Verified | [Metrics.h](include/Metrics.h:25), [Metrics.cpp](src/Metrics.cpp:35) | Counters are atomics; `reset()` has a concurrent snapshot hazard. |
| Logger | Implemented / Not used in scheduler | [Logger.h](include/Logger.h:12), [Logger.cpp](src/Logger.cpp:9) | Not integrated into core scheduling paths. |
| CTest integration | Implemented / Verified | [CMakeLists.txt](CMakeLists.txt:91) | Single test executable. |
| MSVC ASan | Implemented / Verified locally | [CMakeLists.txt](CMakeLists.txt:26), [README.md](README.md:80) | Requires runtime DLL on `PATH` in some shells. |
| GCC/Clang ASan | Implemented / Not executed locally | [CMakeLists.txt](CMakeLists.txt:30) | Configuration guarded. |
| GCC/Clang UBSan | Implemented / Not executed locally | [CMakeLists.txt](CMakeLists.txt:38) | Rejected under MSVC. |
| GCC/Clang Linux TSan | Implemented / Not executed locally | [CMakeLists.txt](CMakeLists.txt:47) | Rejected on Windows/MSVC and incompatible combinations. |
| GitHub Actions/CI | Not present | Repository has no `.github/workflows` directory | The project does not execute sanitizer/build matrices automatically. |
| Benchmark | Implemented / Verified | [benchmark.cpp](benchmarks/benchmark.cpp:105) | Actual timing; no fixed-machine claim. Generated files exist. |
| Stress tests | Implemented / Verified | [test_stress_lifecycle.cpp](tests/test_stress_lifecycle.cpp:9), [test_workstealing.cpp](tests/test_workstealing.cpp:9) | 4000 and 1800 task workloads. |
| Documentation | Implemented | [README.md](README.md:1), [docs/](docs/) | Claims should be cross-checked against source; baseline report is historical. |
