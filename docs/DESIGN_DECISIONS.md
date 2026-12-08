# Design Decisions

## Mutexes and condition variables

A mutex plus condition variable gives strong correctness, portable semantics, and no polling. Queue operations are short so lock contention is usually manageable.

## Priority queues

Three deques provide deterministic three-level priority and FIFO behavior without heap mutation or per-task heap allocation. `pop` scans from HIGH to LOW.

## Futures and packaged tasks

`std::packaged_task` and `std::future` provide type-safe result delivery and exception propagation. Shared ownership is used because packaged tasks are moved into the queue as callable wrappers.

## Atomics

Atomics track submission, cancellation, and worker lifecycle flags. Metrics counters are relaxed updates because exact cross-counter ordering is not required.

## RAII

The thread pool joins worker threads through shutdown and repeated shutdown calls remain safe. Destructors use RAII to make immediate shutdown a best-effort fallback.

## Work stealing

Per-worker queues reduce hot-lock contention and improve uneven distribution. Mutexes preserve correctness and are easier to audit than lock-free stealing. Round-robin submission plus victim scanning provides understandable work distribution.

## Priority aging

Aging is configurable through each pool constructor and scheduler constructor. It promotes waiting MEDIUM and LOW tasks so sustained HIGH traffic cannot permanently starve them. Task deadlines are practical best-effort metadata and exception handling, not hard real-time guarantees.

## Task metadata

Task metadata is copied to callers and stored under a mutex. Timestamps use `std::chrono::steady_clock`, avoiding wall-clock adjustments.
