# Performance

## Actual AstraQueue 3.0 results

The latest benchmark ran on this Windows machine with 16 hardware threads. It used 2 warm-up iterations and 5 repetitions, exported medians/means/minima/maxima, and covered centralized and work-stealing schedulers. Measured CSV/report files are [benchmark_results.csv](../benchmarks/results/benchmark_results.csv) and [benchmark_report.md](../benchmarks/results/benchmark_report.md).

Representative 3.0 results:

- Large workload: centralized 4 workers, median 0.014299 s.
- Large workload: work stealing 4 workers, median 0.013467 s.
- Medium workload: work stealing 2 workers, median 0.008860 s versus 0.009802 s centralized.
- Mixed workload: work stealing 2 workers, median 0.009942 s versus 0.010345 s centralized.
- Lightweight and submission-volume workloads became slower as worker counts increased because scheduling and synchronization overhead dominated the work.

These are single-machine measurements, not scalability guarantees.


## Methodology

The benchmark executable runs deterministic integer CPU workloads with 50, 500, and 3000 iterations per task. It compares 1, 2, 4, 8, and hardware-concurrency workers using 2000 tasks per configuration. It also includes a lightweight submission workload. Timing begins before submissions and ends after every future is observed.

## Measurements

The executable reports elapsed time, tasks per second, average wall time per task, and speedup relative to the one-worker run. Run it locally and record actual values below; no repository output in this template is fabricated.

| Workload | Worker count | Time (s) | Tasks/s | Avg (us) | Speedup |
|---|---:|---:|---:|---:|---:|
| Small | 1 | — | — | — | — |
| Small | 2 | — | — | — | — |
| Medium | 1 | — | — | — | — |
| Medium | 2 | — | — | — | — |
| Large | 4 | — | — | — | — |
| Hardware | HW | — | — | — | — |

Use release builds for measurements and run several trials to reduce noise.
