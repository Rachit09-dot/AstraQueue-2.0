# Testing

AstraQueue includes a dependency-free test executable that requires no network download. Optional GoogleTest integration can replace or supplement this fallback.

## Covered behavior

- Initialization and futures
- Void/value tasks and exceptions
- Priority and FIFO queues
- Work stealing and 4000-task stress
- Concurrent producers and 1800-task stress
- Aging and deadline failures
- Cancellation and repeated shutdown
- Immediate shutdown and submission rejection
- Metrics, no-loss, and no-duplication checks
- Concurrent shutdown calls
- Destructor safety

## Commands

```powershell
cmake --build build --config Debug
.\build\Debug\astraqueue_tests.exe
ctest --test-dir build -C Debug --output-on-failure

cmake --build build --config Release
.\build\Release\astraqueue_tests.exe
ctest --test-dir build -C Release --output-on-failure
```

Repeated stress:

```powershell
for ($i = 1; $i -le 20; $i++) { .\build\Release\astraqueue_tests.exe }
```

## Actual validation performed

- Baseline Debug suite: passed.
- Baseline Release suite: passed.
- Baseline repeated Release suite: 20/20 passed.
- AstraQueue 3.0 CTest Debug: 1/1 passed.
- AstraQueue 3.0 CTest Release: 1/1 passed.
- AstraQueue 3.0 repeated Release suite: 20/20 passed.
- MSVC AddressSanitizer Debug build: passed.
- MSVC AddressSanitizer Debug test executable: passed with the MSVC ASan runtime DLL on `PATH`.
- CTest under MSVC AddressSanitizer: 1/1 passed with the runtime DLL on `PATH`.
- UBSan: not supported by MSVC and was not executed on this Windows environment.
- TSan: not supported by MSVC/Windows and was not executed on this Windows environment.

## Sanitizers

MSVC AddressSanitizer:

```powershell
cmake -S . -B build-asan -G "Visual Studio 17 2022" -A x64 -DASTRAQUEUE_ENABLE_ASAN=ON
cmake --build build-asan --config Debug
```

GCC/Clang sanitizer builds:

```bash
cmake -S . -B build-asan -DASTRAQUEUE_ENABLE_ASAN=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-asan
cmake -S . -B build-ubsan -DASTRAQUEUE_ENABLE_UBSAN=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-ubsan
cmake -S . -B build-tsan -DASTRAQUEUE_ENABLE_TSAN=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-tsan
```

Profiling options:

- Windows: Visual Studio Performance Profiler or `dotnet-trace` is not required for C++ CPU sampling; use Visual Studio Analyze > Performance Profiler and measure CPU utilization and thread contention.
- Linux: `perf stat -d ./build/astraqueue_benchmark` and `perf record -g ./build/astraqueue_benchmark`, then `perf report`.
- Lock contention and scheduling: inspect mutex wait regions and thread activity in the sampled profiler.

Sanitizer results are reported only after an executable run has actually completed successfully. None is claimed by the build configuration alone.
