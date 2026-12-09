#include "TaskScheduler.h"

#include <stdexcept>

namespace astraqueue {

TaskScheduler::TaskScheduler(std::size_t workerCount, SchedulerArchitecture architecture,
                             std::chrono::nanoseconds agingThreshold)
    : architecture_(architecture),
      pool_(architecture == SchedulerArchitecture::WORK_STEALING
                ? std::variant<std::unique_ptr<ThreadPool>, std::unique_ptr<WorkStealingThreadPool>>(
                      std::in_place_type<std::unique_ptr<WorkStealingThreadPool>>,
                      std::make_unique<WorkStealingThreadPool>(workerCount, agingThreshold))
                : std::variant<std::unique_ptr<ThreadPool>, std::unique_ptr<WorkStealingThreadPool>>(
                      std::in_place_type<std::unique_ptr<ThreadPool>>,
                      std::make_unique<ThreadPool>(workerCount, agingThreshold))) {
    metrics_.setActiveWorkers(workerCount == 0
        ? std::max<std::size_t>(1, std::thread::hardware_concurrency())
        : workerCount);
}

TaskScheduler::~TaskScheduler() {
    shutdown(true);
}

bool TaskScheduler::cancelTask(TaskId id) {
    std::lock_guard<std::mutex> lockTasks(tasksMutex_);
    auto it = tasks_.find(id);
    if (it == tasks_.end()) return false;
    if (it->second.status == TaskStatus::RUNNING ||
        it->second.status == TaskStatus::COMPLETED ||
        it->second.status == TaskStatus::FAILED ||
        it->second.status == TaskStatus::CANCELLED) {
        return false;
    }

    it->second.status = TaskStatus::CANCELLED;
    it->second.completedAt = Clock::now();
    metrics_.taskCancelled();
    {
        std::lock_guard<std::mutex> lockCancel(cancellationsMutex_);
        if (auto cancelIt = cancellations_.find(id); cancelIt != cancellations_.end()) {
            cancelIt->second->store(true, std::memory_order_release);
            cancellations_.erase(cancelIt);
        }
    }
    return true;
}

TaskInfo TaskScheduler::getTaskInfo(TaskId id) const {
    std::lock_guard<std::mutex> lock(tasksMutex_);
    auto it = tasks_.find(id);
    if (it == tasks_.end()) throw std::out_of_range("Unknown task ID");
    return it->second;
}

MetricsSnapshot TaskScheduler::getMetrics() const { return metrics_.snapshot(); }
std::size_t TaskScheduler::workerCount() const noexcept {
    return std::visit([](const auto& pool) { return pool->workerCount(); }, pool_);
}
std::size_t TaskScheduler::pendingTaskCount() const {
    return std::visit([](const auto& pool) { return pool->pendingTaskCount(); }, pool_);
}

void TaskScheduler::finishTask(TaskId id, TaskStatus status, std::chrono::nanoseconds duration) {
    {
        std::lock_guard<std::mutex> lock(tasksMutex_);
        auto it = tasks_.find(id);
        if (it != tasks_.end()) {
            it->second.status = status;
            it->second.completedAt = Clock::now();
        }
    }
    {
        std::lock_guard<std::mutex> lock(cancellationsMutex_);
        cancellations_.erase(id);
    }
    if (status == TaskStatus::COMPLETED) metrics_.taskCompleted(duration);
    else metrics_.taskFailed(duration);
}

void TaskScheduler::shutdown(bool immediate) {
    std::lock_guard<std::mutex> lock(shutdownMutex_);
    if (immediate) {
        std::lock_guard<std::mutex> taskLock(tasksMutex_);
        for (auto& [id, info] : tasks_) {
            if (info.status == TaskStatus::PENDING) {
                info.status = TaskStatus::CANCELLED;
                info.completedAt = Clock::now();
                metrics_.taskCancelled();
                std::lock_guard<std::mutex> cancelLock(cancellationsMutex_);
                if (auto it = cancellations_.find(id); it != cancellations_.end()) {
                    it->second->store(true, std::memory_order_release);
                    cancellations_.erase(it);
                }
            }
        }
    }
    std::visit([immediate](auto& pool) {
        // Scheduler-level immediate shutdown marks PENDING metadata and cancellation
        // flags first. Drain wrappers through the pool instead of destroying them so
        // futures receive TaskCancelledException rather than broken-promise errors.
        pool->shutdown(immediate);
    }, pool_);
}

void TaskScheduler::wait() {
    std::lock_guard<std::mutex> lock(shutdownMutex_);
    std::visit([](auto& pool) { pool->wait(); }, pool_);
}

} // namespace astraqueue
