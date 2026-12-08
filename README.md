# AstraQueue 2.0

AstraQueue 2.0 is a C++20 concurrent task execution framework with centralized and mutex-protected work-stealing schedulers, priority aging, deadlines, cancellation, futures, exception propagation, metrics, and graceful lifecycle management.

## Requirements

- C++20 compiler (MSVC or MinGW GCC)
- CMake 3.16+
- Windows or Linux

## Build

### Windows MinGW
```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

### Windows MSVC
```powershell
cmake -S . -B build
cmake --build build --config Release
```

### Linux
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Run

Windows executable paths include `build\Release\`, or omit `Release` for a single-config generator:

```powershell
.\build\astraqueue_demo.exe
.\build\astraqueue_benchmark.exe
.\build\astraqueue_tests.exe
```

Linux:

```bash
./build/astraqueue_demo
./build/astraqueue_benchmark
./build/astraqueue_tests
```

Run tests through CTest:

```bash
ctest --test-dir build --output-on-failure -C Release
```

## Targets

- `astraqueue_demo` — polished console demonstration
- `astraqueue_benchmark` — actual CPU/submission timing benchmark
- `astraqueue_priority_example` — priority queue demonstration
- `astraqueue_benchmark_example` — placeholder-compatible target
- `astraqueue_tests` — dependency-free test executable

## Features

- Fixed-size worker pool using `std::thread`
- Three-level priority queues with FIFO within each priority
- `std::future`/`std::packaged_task` result delivery
- Exception propagation and worker isolation
- Pre-start task cancellation
- Graceful and immediate shutdown
- Thread-safe metrics
- RAII lifecycle and repeated/concurrent shutdown safety
- Centralized and work-stealing scheduling architectures
- Configurable priority aging and practical task deadlines
- Waiting-time and lifecycle metadata
- Stress, work-stealing, aging, cancellation, and shutdown regression coverage

## Known limitations

- Cancellation is cooperative and can only reliably stop a task before it begins; it cannot interrupt an already-running user function.
- High priority tasks can starve lower priority work under sustained high-priority submission.
- The priority queue uses one mutex, favoring correctness and simplicity over lock-free performance.
- Benchmark numbers vary by machine and compiler and are intentionally never fabricated.

## Benchmark

```powershell
cmake --build build --config Release
.\build\Release\astraqueue_benchmark.exe
```

Actual benchmark exports are in [benchmark_results.csv](benchmarks/results/benchmark_results.csv) and [benchmark_report.md](benchmarks/results/benchmark_report.md). On the measured 16-thread Windows machine, centralized large workload reached 2.03x at four workers; work stealing reached 1.87x at four workers. Medium work-stealing reached 0.006395 s at two workers versus 0.006759 s centralized. Lightweight and submission-volume workloads became slower as worker count increased because scheduling and synchronization overhead dominated the work.

## Demo

```powershell
.\build\Release\astraqueue_demo.exe centralized
.\build\Release\astraqueue_demo.exe work-stealing
```

## Documentation

See [Architecture](docs/ARCHITECTURE.md), [Concurrency model](docs/CONCURRENCY_MODEL.md), [Design decisions](docs/DESIGN_DECISIONS.md), [Performance](docs/PERFORMANCE.md), [Testing](docs/TESTING.md), and [Codebase audit](docs/CODEBASE_AUDIT.md).
