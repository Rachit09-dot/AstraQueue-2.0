#pragma once

#include "TaskQueue.h"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <condition_variable>
#include <type_traits>
#include <stdexcept>
#include <thread>
#include <vector>

namespace astraqueue {

enum class SchedulerArchitecture { CENTRALIZED, WORK_STEALING };

class ThreadPool {
public:
    explicit ThreadPool(std::size_t workerCount = 0,
                        std::chrono::nanoseconds agingThreshold = std::chrono::seconds(1));
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    template<typename Function>
    auto submit(TaskPriority priority, Function&& function)
        -> std::future<std::invoke_result_t<std::decay_t<Function>>> {
        using Result = std::invoke_result_t<std::decay_t<Function>>;
        if (accepting_.load(std::memory_order_acquire) == false) {
            throw std::runtime_error("Cannot submit tasks after shutdown");
        }

        auto task = std::make_shared<std::packaged_task<Result()>>(std::forward<Function>(function));
        std::future<Result> future = task->get_future();
        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            if (!accepting_.load(std::memory_order_acquire)) {
                throw std::runtime_error("Cannot submit tasks after shutdown");
            }
            queue_.push(priority, WorkItem{priority, Clock::now(),
                                           [task = std::move(task)]() mutable { (*task)(); }});
            ++submittedTasks_;
        }
        cv_.notify_one();
        return future;
    }

    void shutdown(bool immediate = false);
    void wait();
    std::size_t workerCount() const noexcept { return workers_.size(); }
    std::size_t pendingTaskCount() const;
    std::size_t submittedTaskCount() const noexcept { return submittedTasks_.load(); }

private:
    struct WorkItem {
        TaskPriority priority;
        Timestamp submittedAt;
        std::function<void()> function;
    };

    void workerLoop();

    TaskQueue<WorkItem> queue_;
    mutable std::mutex queueMutex_;
    mutable std::mutex shutdownMutex_;
    std::condition_variable cv_;
    std::vector<std::thread> workers_;
    std::atomic<bool> accepting_{true};
    std::atomic<bool> stopping_{false};
    std::atomic<std::size_t> submittedTasks_{0};
    std::chrono::nanoseconds agingThreshold_{std::chrono::seconds(1)};
};

} // namespace astraqueue
