# AstraQueue Improvement Roadmap

## P0 — Correctness and lifecycle safety

1. **Validate priority values**
   - Add public enum-range checks in [TaskQueue.h](include/TaskQueue.h:18), [ThreadPool.h](include/ThreadPool.h:31), and [WorkStealingThreadPool.h](include/WorkStealingThreadPool.h:29).
   - Throw `std::invalid_argument` before array indexing.

2. **Make `wait()` semantics safe and explicit**
   - Decide whether `wait()` means drain or join.
   - Recommended API: `wait()` waits for accepted work to finish without joining; `shutdownAndWait()` performs graceful shutdown and joins. Reject wait-before-shutdown or implement a safe one-shot wait state.

3. **Reject or prevent shutdown called from worker threads**
   - Use `std::this_thread::get_id()` and separate worker-ID sets or thread-local worker marker.
   - Never join the current thread. Offer asynchronous deferred shutdown or a caller-only API.

4. **Formalize direct-pool immediate shutdown**
   - Add framework cancellation to pooled work, or return an explicit removed-task status/future exception.
   - Test direct `ThreadPool` and `WorkStealingThreadPool` futures after immediate shutdown.

5. **Prune completed task state**
   - Erase normal-completion cancellation entries immediately after execution.
   - Add optional metadata retention by time/count rather than retaining every task forever.

6. **Make metrics reset safe**
   - Use one mutex/sequence or remove `Metrics::reset()` as public API.
   - Ensure `startedAt_`, counters, and active-worker state reset atomically.

## P1 — API and concurrency robustness

7. **Replace deadline sentinel with `std::optional`**
   - [TaskScheduler.h](include/TaskScheduler.h:44) should expose an optional deadline internally and publicly.
   - Preserve source compatibility by keeping existing overloads where possible.

8. **Add aging threshold validation**
   - Reject negative values.
   - Saturate threshold doubling or use a bounded promotion helper.

9. **Add task-ID exhaustion handling**
   - Reserve or detect the rollover boundary.
   - Return an error/stop submissions instead of reusing live IDs.

10. **Add coherent metrics snapshots**
    - Use a sequence lock or snapshot epoch to publish consistent counters.
    - Define pending/running semantics precisely.

11. **Improve metadata and cancellation transition atomicity**
    - Retain one lock domain for status and cancellation whenever practical.
    - Add cancellation-time tests racing worker start, deadline start, and scheduler shutdown.

12. **Improve work-stealing scheduling**
    - Replace round-robin-only submission with owner hints or a weighted owner assignment.
    - Avoid repeated full victim scans through bounded steal-attempt loops.
    - Consider backoff/spin/yield policies and add stealing accounting metrics.

## P2 — Build, sanitizer, and CI

13. **Test sanitizer configurations in CI**
    - Linux GCC: ASan, UBSan, and TSan in separate jobs.
    - Linux Clang: ASan/UBSan/TSan jobs where supported.
    - Windows MSVC: ASan job with runtime discovery/copying.

14. **Ensure MSVC ASan runtime is available to CTest**
    - Copy or locate `clang_rt.asan_dynamic-x86_64.dll` next to test executables or in the test environment `PATH`.
    - [CMakeLists.txt](CMakeLists.txt:26) should provide a documented, reproducible CTest runtime setup.

15. **Add a CI workflow matrix**
    - Use `.github/workflows/build-test.yml` for normal Debug/Release builds.
    - Use separate sanitizer workflows or jobs with no incompatible option combinations.

16. **Check supported compiler/configuration combinations explicitly**
    - MinGW TSan/UBSan support may differ by runtime; detect and document rather than accepting compiler ID alone.
    - Verify ASan+UBSan combinations in GCC/Clang and keep TSan exclusive.

## P2 — Testing

17. **Split CTest registrations**
    - Run one test executable with subcommands or split tests into separate executables.
    - Register individual CTest cases for cancellation, shutdown, deadlines, work stealing, and stress.

18. **Add race-focused tests**
    - Concurrent submit and shutdown.
    - Concurrent cancel and worker start.
    - Immediate shutdown and future observation.
    - Concurrent `shutdown()` and `wait()` calls.
    - Worker-thread shutdown calls.
    - Direct-pool repeated/first shutdown.

19. **Add metadata and metrics tests**
    - Assert `deadlineMisses`, running count, cancellation count, and pending count during transitions.
    - Add retention and ID-generation tests.

20. **Run tests repeatedly under sanitizers**
    - Add 100-run or randomized stress scripts.
    - Keep normal CTest fast and mark long stress cases separately.

## P2 — Benchmark improvements

21. **Clarify benchmark baselines**
    - Name the direct-loop baseline explicitly.
    - Add one-scheduler-worker and direct-loop columns in separate fields.
    - Document warmups, CPU affinity, background-load controls, and machine configuration.

22. **Make benchmark output location deterministic**
    - Add `--output-dir` and `--repetitions` options.
    - Anchor default output to the repository or executable location.

23. **Expand benchmark correctness checks**
    - Verify sink or result counts after every workload.
    - Record scheduler configuration, compiler, OS, CPU model, and commit ID.

24. **Add statistically useful output**
    - Report percentile or confidence interval data where justified.
    - Keep raw timing rows and avoid overwriting previous machine results without provenance.

## P3 — Documentation and public API

25. **Update 2.0/3.0 version guidance**
    - [README.md](README.md:1) is 3.0; 2.0 historical docs and source should be tagged or branched.
    - Document migration and backward compatibility.

26. **Publish a complete API contract**
    - `wait()`, shutdown behavior, immediate futures, cancellation, deadline semantics, and metadata retention.
    - State thread-safety guarantees and prohibited self-shutdown usage.

27. **Integrate or remove Logger**
    - Use the logger from pool/scheduler lifecycle paths, or mark it utility-only.
    - Allow log sink/lifetime ownership to be explicit.

## Verification gates

Before the next release, require:

- All normal Debug/Release builds pass on supported platforms.
- CTest 100/100 repeated runs pass for the stress suite.
- ASan and UBSan pass in Linux GCC/Clang jobs.
- TSan passes in a Linux GCC/Clang job with no ASan/UBSan.
- MSVC ASan passes with CTest runtime discovery.
- Direct-pool cancellation semantics are tested.
- Invalid priority and malformed aging/deadline inputs are tested.
- Concurrent shutdown and submit/cancel/start race tests pass.
- Benchmark reports include machine/CPU/compiler metadata and an explicit baseline.
