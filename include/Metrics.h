#pragma once

#include <atomic>
#include <cstddef>
#include <chrono>
#include <cstdint>
#include <mutex>

namespace astraqueue {

struct MetricsSnapshot {
    std::uint64_t submitted{0};
    std::uint64_t completed{0};
    std::uint64_t failed{0};
    std::uint64_t cancelled{0};
    std::uint64_t pending{0};
    std::uint64_t activeWorkers{0};
    std::chrono::nanoseconds totalExecutionTime{0};
    std::chrono::nanoseconds averageExecutionTime{0};
    std::chrono::nanoseconds maximumExecutionTime{0};
    double throughputPerSecond{0.0};
    std::uint64_t running{0};
    std::uint64_t deadlineMisses{0};
};

class Metrics {
public:
    void taskSubmitted() noexcept;
    void taskStarted() noexcept;
    void taskCompleted(std::chrono::nanoseconds duration) noexcept;
    void taskFailed(std::chrono::nanoseconds duration) noexcept;
    void taskCancelled() noexcept;
    void deadlineMissed() noexcept;
    void setActiveWorkers(std::uint64_t count) noexcept;
    MetricsSnapshot snapshot() const noexcept;
    void reset() noexcept;

private:
    mutable std::mutex lifecycleMutex_;
    std::chrono::steady_clock::time_point startedAt_{std::chrono::steady_clock::now()};
    std::atomic<std::uint64_t> submitted_{0};
    std::atomic<std::uint64_t> completed_{0};
    std::atomic<std::uint64_t> failed_{0};
    std::atomic<std::uint64_t> cancelled_{0};
    std::atomic<std::uint64_t> running_{0};
    std::atomic<std::uint64_t> deadlineMisses_{0};
    std::atomic<std::uint64_t> activeWorkers_{0};
    std::atomic<std::int64_t> totalExecutionNanoseconds_{0};
    std::atomic<std::int64_t> maximumExecutionNanoseconds_{0};
};

} // namespace astraqueue
