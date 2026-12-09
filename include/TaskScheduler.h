#pragma once

#include "Metrics.h"
#include "Task.h"
#include "ThreadPool.h"
#include "WorkStealingThreadPool.h"

#include <algorithm>
#include <atomic>
#include <memory>
#include <thread>
#include <type_traits>
#include <future>
#include <mutex>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <variant>

namespace astraqueue {

template<typename T>
struct TaskSubmission {
    TaskId id;
    std::future<T> future;
};

class TaskScheduler {
public:
    explicit TaskScheduler(std::size_t workerCount = 0,
                           SchedulerArchitecture architecture = SchedulerArchitecture::CENTRALIZED,
                           std::chrono::nanoseconds agingThreshold = std::chrono::seconds(1));
    ~TaskScheduler();

    TaskScheduler(const TaskScheduler&) = delete;
    TaskScheduler& operator=(const TaskScheduler&) = delete;

    template<typename Function>
    auto submit(Function&& function, TaskPriority priority = TaskPriority::MEDIUM)
        -> TaskSubmission<std::invoke_result_t<std::decay_t<Function>>> {
        return submitInternal(std::forward<Function>(function), priority, Timestamp{});
    }

    template<typename Function>
    auto submitWithDeadline(Function&& function, Timestamp deadline,
                            TaskPriority priority = TaskPriority::MEDIUM)
        -> TaskSubmission<std::invoke_result_t<std::decay_t<Function>>> {
        return submitInternal(std::forward<Function>(function), priority, deadline);
    }

    bool cancelTask(TaskId id);
    TaskInfo getTaskInfo(TaskId id) const;
    MetricsSnapshot getMetrics() const;
    std::size_t workerCount() const noexcept;
    SchedulerArchitecture architecture() const noexcept { return architecture_; }
    std::size_t pendingTaskCount() const;

    void shutdown(bool immediate = false);
    void wait();

private:
    template<typename Function>
    auto submitInternal(Function&& function, TaskPriority priority, Timestamp deadline)
        -> TaskSubmission<std::invoke_result_t<std::decay_t<Function>>> {
        using Result = std::invoke_result_t<std::decay_t<Function>>;
        if (!isValidPriority(priority)) throw std::invalid_argument("Invalid task priority");
        const TaskId id = nextTaskId_.fetch_add(1, std::memory_order_relaxed);
        const Timestamp submitted = Clock::now();
        {
            std::lock_guard<std::mutex> lock(tasksMutex_);
            tasks_[id] = TaskInfo{id, priority, TaskStatus::PENDING,
                                  submitted, Timestamp{}, Timestamp{}, deadline, std::chrono::nanoseconds{0}};
        }

        std::shared_ptr<std::atomic<bool>> cancelled = std::make_shared<std::atomic<bool>>(false);
        {
            std::lock_guard<std::mutex> lock(cancellationsMutex_);
            cancellations_[id] = cancelled;
        }

        auto task = [this, id, deadline, cancelled, function = std::forward<Function>(function)]() mutable -> Result {
            const Timestamp started = Clock::now();
            {
                std::lock_guard<std::mutex> lock(tasksMutex_);
                auto it = tasks_.find(id);
                if (it == tasks_.end()) throw TaskCancelledException(id);
                it->second.startedAt = started;
                it->second.waitingTime = std::chrono::duration_cast<std::chrono::nanoseconds>(started - it->second.submittedAt);
                if (cancelled->load(std::memory_order_acquire) || it->second.status == TaskStatus::CANCELLED) {
                    throw TaskCancelledException(id);
                }
                it->second.status = TaskStatus::RUNNING;
            }

            if (cancelled->load(std::memory_order_acquire)) throw TaskCancelledException(id);
            metrics_.taskStarted();
            try {
                if (deadline.time_since_epoch().count() != 0 && Clock::now() > deadline) {
                    metrics_.deadlineMissed();
                    throw TaskDeadlineExceededException(id);
                }
                if constexpr (std::is_void_v<Result>) {
                    function();
                    const auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
                    finishTask(id, TaskStatus::COMPLETED, duration);
                } else {
                    Result result = function();
                    const auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
                    finishTask(id, TaskStatus::COMPLETED, duration);
                    return result;
                }
            } catch (...) {
                const auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
                finishTask(id, TaskStatus::FAILED, duration);
                throw;
            }
        };

        try {
            std::future<Result> future;
            std::visit([&](auto& pool) {
                future = pool->submit(priority, std::move(task));
            }, pool_);
            metrics_.taskSubmitted();
            return TaskSubmission<Result>{id, std::move(future)};
        } catch (...) {
            {
                std::lock_guard<std::mutex> lock(tasksMutex_);
                tasks_.erase(id);
            }
            {
                std::lock_guard<std::mutex> lock(cancellationsMutex_);
                cancellations_.erase(id);
            }
            throw;
        }
    }

    void finishTask(TaskId id, TaskStatus status, std::chrono::nanoseconds duration);

    mutable std::mutex shutdownMutex_;
    SchedulerArchitecture architecture_;
    std::variant<std::unique_ptr<ThreadPool>, std::unique_ptr<WorkStealingThreadPool>> pool_;
    mutable std::mutex tasksMutex_;
    mutable std::mutex cancellationsMutex_;
    std::unordered_map<TaskId, TaskInfo> tasks_;
    std::unordered_map<TaskId, std::shared_ptr<std::atomic<bool>>> cancellations_;
    std::atomic<TaskId> nextTaskId_{1};
    Metrics metrics_;
};

} // namespace astraqueue
