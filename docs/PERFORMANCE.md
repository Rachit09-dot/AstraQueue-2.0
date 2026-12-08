# Performance

## Actual AstraQueue 2.0 results

The benchmark ran on a Windows machine with 16 hardware threads. It used 2 warm-up iterations and 5 repetitions, exported medians/means/minima/maxima, and covered centralized and work-stealing schedulers. Measured CSV/report files are [benchmark_results.csv](../benchmarks/results/benchmark_results.csv) and [benchmark_report.md](../benchmarks/results/benchmark_report.md).

Representative results:

- Large workload: centralized 4 workers, median 0.009528 s and approximately 2.03x direct single-thread reference.
- Large workload: work stealing 4 workers, median 0.010356 s and approximately 1.87x direct single-thread reference.
- Medium workload: work stealing 2 workers improved on centralized 2 workers, 0.006395 s versus 0.006759 s median.
- Lightweight workload: centralized 16-worker median 0.047888 s; work-stealing 16-worker median 0.041931 s. Both are dominated by scheduling overhead relative to tiny tasks.
- Submission-volume workload: work stealing remained competitive but scheduler overhead grew with worker and submission volume.

These are historical single-machine measurements, not scalability claims.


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
