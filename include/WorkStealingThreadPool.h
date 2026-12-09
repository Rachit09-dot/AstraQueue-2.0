#pragma once

#include "Task.h"

#include <array>
#include <atomic>
#include <deque>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>

namespace astraqueue {

class WorkStealingThreadPool {
public:
    explicit WorkStealingThreadPool(std::size_t workerCount = 0,
                                    std::chrono::nanoseconds agingThreshold = std::chrono::seconds(1));
    ~WorkStealingThreadPool();

    WorkStealingThreadPool(const WorkStealingThreadPool&) = delete;
    WorkStealingThreadPool& operator=(const WorkStealingThreadPool&) = delete;

    template<typename Function>
    auto submit(TaskPriority priority, Function&& function)
        -> std::future<std::invoke_result_t<std::decay_t<Function>>> {
        using Result = std::invoke_result_t<std::decay_t<Function>>;
        if (!isValidPriority(priority)) throw std::invalid_argument("Invalid task priority");
        auto cancelled = std::make_shared<std::atomic<bool>>(false);
        auto task = std::make_shared<std::packaged_task<Result()>>(
            [cancelled, function = std::forward<Function>(function)]() mutable -> Result {
                if (cancelled->load(std::memory_order_acquire)) throw TaskCancelledException(0);
                if constexpr (std::is_void_v<Result>) {
                    function();
                } else {
                    return function();
                }
            });
        std::future<Result> future = task->get_future();

        {
            std::lock_guard<std::mutex> lifecycleLock(lifecycleMutex_);
            if (!accepting_.load(std::memory_order_acquire)) {
                throw std::runtime_error("Cannot submit tasks after shutdown");
            }

            const std::size_t worker = nextWorker_.fetch_add(1, std::memory_order_relaxed) % queues_.size();
            {
                std::lock_guard<std::mutex> queueLock(queues_[worker]->mutex);
                queues_[worker]->tasks[static_cast<std::size_t>(priority)].push_back(
                    WorkItem{
                        priority,
                        Clock::now(),
                        [task]() mutable { (*task)(); },
                        cancelled,
                        [task, cancelled]() mutable {
                            cancelled->store(true, std::memory_order_release);
                            try { (*task)(); } catch (...) {}
                        }});
            }
            ++pendingTasks_;
            ++submittedTasks_;
        }
        cv_.notify_one();
        return future;
    }

    void shutdown(bool immediate = false);
    void wait();
    std::size_t workerCount() const noexcept { return workers_.size(); }
    std::size_t pendingTaskCount() const noexcept { return pendingTasks_.load(std::memory_order_relaxed); }
    std::size_t submittedTaskCount() const noexcept { return submittedTasks_.load(std::memory_order_relaxed); }

private:
    struct WorkItem {
        TaskPriority priority;
        Timestamp submittedAt;
        std::function<void()> function;
        std::shared_ptr<std::atomic<bool>> cancelled;
        std::function<void()> cancel;
    };

    struct LocalQueue {
        std::mutex mutex;
        std::array<std::deque<WorkItem>, 3> tasks;
    };

    bool popLocal(std::size_t worker, std::function<void()>& function);
    bool steal(std::size_t worker, std::function<void()>& function);
    void workerLoop(std::size_t worker);

    std::chrono::nanoseconds agingThreshold_;
    mutable std::mutex lifecycleMutex_;
    mutable std::mutex shutdownMutex_;
    std::condition_variable cv_;
    std::vector<std::unique_ptr<LocalQueue>> queues_;
    std::vector<std::thread> workers_;
    std::atomic<std::size_t> nextWorker_{0};
    std::atomic<std::size_t> pendingTasks_{0};
    std::atomic<std::size_t> submittedTasks_{0};
    std::atomic<bool> accepting_{true};
    std::atomic<bool> stopping_{false};
};

} // namespace astraqueue
