#include "Metrics.h"

#include <algorithm>
#include <chrono>

namespace astraqueue {

void Metrics::taskSubmitted() noexcept { submitted_.fetch_add(1, std::memory_order_relaxed); }
void Metrics::taskStarted() noexcept { running_.fetch_add(1, std::memory_order_relaxed); }

void Metrics::taskCompleted(std::chrono::nanoseconds duration) noexcept {
    completed_.fetch_add(1, std::memory_order_relaxed);
    running_.fetch_sub(1, std::memory_order_relaxed);
    totalExecutionNanoseconds_.fetch_add(duration.count(), std::memory_order_relaxed);
    std::int64_t previous = maximumExecutionNanoseconds_.load(std::memory_order_relaxed);
    while (previous < duration.count() &&
           !maximumExecutionNanoseconds_.compare_exchange_weak(previous, duration.count(),
                                                               std::memory_order_relaxed)) {}
}

void Metrics::taskFailed(std::chrono::nanoseconds duration) noexcept {
    failed_.fetch_add(1, std::memory_order_relaxed);
    running_.fetch_sub(1, std::memory_order_relaxed);
    totalExecutionNanoseconds_.fetch_add(duration.count(), std::memory_order_relaxed);
    std::int64_t previous = maximumExecutionNanoseconds_.load(std::memory_order_relaxed);
    while (previous < duration.count() &&
           !maximumExecutionNanoseconds_.compare_exchange_weak(previous, duration.count(),
                                                               std::memory_order_relaxed)) {}
}

void Metrics::taskCancelled() noexcept { cancelled_.fetch_add(1, std::memory_order_relaxed); }
void Metrics::deadlineMissed() noexcept { deadlineMisses_.fetch_add(1, std::memory_order_relaxed); }
void Metrics::setActiveWorkers(std::uint64_t count) noexcept { activeWorkers_.store(count, std::memory_order_relaxed); }

MetricsSnapshot Metrics::snapshot() const noexcept {
    std::lock_guard<std::mutex> lock(lifecycleMutex_);
    const std::uint64_t finished = completed_.load(std::memory_order_relaxed) + failed_.load(std::memory_order_relaxed);
    const std::uint64_t submitted = submitted_.load(std::memory_order_relaxed);
    const std::uint64_t cancelled = cancelled_.load(std::memory_order_relaxed);
    const std::uint64_t running = running_.load(std::memory_order_relaxed);

    const std::int64_t totalNs = totalExecutionNanoseconds_.load(std::memory_order_relaxed);
    const std::uint64_t measured = completed_.load(std::memory_order_relaxed) + failed_.load(std::memory_order_relaxed);
    const std::int64_t averageNs = measured == 0 ? 0 : totalNs / static_cast<std::int64_t>(measured);
    (void)running;

    const double elapsedSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - startedAt_).count();
    const double throughput = elapsedSeconds > 0.0
        ? static_cast<double>(completed_.load(std::memory_order_relaxed)) / elapsedSeconds
        : 0.0;

    const std::uint64_t accounted = finished + cancelled + running;
    return MetricsSnapshot{
        submitted,
        completed_.load(std::memory_order_relaxed),
        failed_.load(std::memory_order_relaxed),
        cancelled,
        submitted > accounted ? submitted - accounted : 0,
        activeWorkers_.load(std::memory_order_relaxed),
        std::chrono::nanoseconds(totalNs),
        std::chrono::nanoseconds(averageNs),
        std::chrono::nanoseconds(maximumExecutionNanoseconds_.load(std::memory_order_relaxed)),
        throughput,
        running,
        deadlineMisses_.load(std::memory_order_relaxed)
    };
}

void Metrics::reset() noexcept {
    std::lock_guard<std::mutex> lock(lifecycleMutex_);
    startedAt_ = std::chrono::steady_clock::now();
    submitted_.store(0); completed_.store(0); failed_.store(0); cancelled_.store(0);
    running_.store(0); deadlineMisses_.store(0); activeWorkers_.store(0); totalExecutionNanoseconds_.store(0);
    maximumExecutionNanoseconds_.store(0);
}

} // namespace astraqueue
