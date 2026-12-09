#include "WorkStealingThreadPool.h"

#include <algorithm>
#include <array>
#include <deque>
#include <stdexcept>

namespace astraqueue {

WorkStealingThreadPool::WorkStealingThreadPool(std::size_t workerCount,
                                               std::chrono::nanoseconds agingThreshold)
    : agingThreshold_(agingThreshold) {
    if (agingThreshold_ < std::chrono::nanoseconds::zero()) {
        throw std::invalid_argument("Aging threshold cannot be negative");
    }
    if (workerCount == 0) workerCount = std::max<std::size_t>(1, std::thread::hardware_concurrency());
    queues_.reserve(workerCount);
    workers_.reserve(workerCount);
    for (std::size_t i = 0; i < workerCount; ++i) {
        queues_.push_back(std::make_unique<LocalQueue>());
    }
    for (std::size_t i = 0; i < workerCount; ++i) {
        workers_.emplace_back([this, i] { workerLoop(i); });
    }
}

WorkStealingThreadPool::~WorkStealingThreadPool() { shutdown(true); }

bool WorkStealingThreadPool::popLocal(std::size_t worker, std::function<void()>& function) {
    LocalQueue& queue = *queues_[worker];
    std::lock_guard<std::mutex> lock(queue.mutex);
    const Timestamp now = Clock::now();

    for (std::size_t effective = 0; effective < 3; ++effective) {
        for (std::size_t original = 0; original < 3; ++original) {
            auto& deq = queue.tasks[original];
            if (deq.empty()) continue;
            auto& item = deq.front();
            std::size_t promoted = original;
            const auto waited = now - item.submittedAt;
            if (item.priority == TaskPriority::MEDIUM && waited >= agingThreshold_) promoted = 0;
            if (item.priority == TaskPriority::LOW) {
                const std::int64_t thresholdCount = agingThreshold_.count();
                const std::int64_t twiceCount = thresholdCount > (std::chrono::nanoseconds::max().count() / 2)
                    ? std::chrono::nanoseconds::max().count() : thresholdCount * 2;
                if (waited >= std::chrono::nanoseconds(twiceCount)) promoted = 0;
                else if (waited >= agingThreshold_) promoted = 1;
            }
            if (promoted == effective) {
                function = std::move(item.function);
                deq.pop_front();
                pendingTasks_.fetch_sub(1, std::memory_order_relaxed);
                return true;
            }
        }
    }
    return false;
}

bool WorkStealingThreadPool::steal(std::size_t worker, std::function<void()>& function) {
    const Timestamp now = Clock::now();
    for (std::size_t offset = 1; offset < queues_.size(); ++offset) {
        const std::size_t victim = (worker + offset) % queues_.size();
        LocalQueue& queue = *queues_[victim];
        std::lock_guard<std::mutex> lock(queue.mutex);

        for (std::size_t effective = 0; effective < 3; ++effective) {
            for (std::size_t original = 0; original < 3; ++original) {
                auto& deq = queue.tasks[original];
                if (deq.empty()) continue;
                auto& item = deq.front();

                std::size_t promoted = original;
                const auto waited = now - item.submittedAt;
                if (item.priority == TaskPriority::MEDIUM && waited >= agingThreshold_) promoted = 0;
                if (item.priority == TaskPriority::LOW) {
                    const std::int64_t thresholdCount = agingThreshold_.count();
                    const std::int64_t twiceCount = thresholdCount > (std::chrono::nanoseconds::max().count() / 2)
                        ? std::chrono::nanoseconds::max().count() : thresholdCount * 2;
                    if (waited >= std::chrono::nanoseconds(twiceCount)) promoted = 0;
                    else if (waited >= agingThreshold_) promoted = 1;
                }

                if (promoted == effective) {
                    function = std::move(item.function);
                    deq.pop_front();
                    pendingTasks_.fetch_sub(1, std::memory_order_relaxed);
                    return true;
                }
            }
        }
    }
    return false;
}

void WorkStealingThreadPool::workerLoop(std::size_t worker) {
    for (;;) {
        std::unique_lock<std::mutex> lifecycleLock(lifecycleMutex_);
        cv_.wait(lifecycleLock, [this] {
            return stopping_.load(std::memory_order_acquire) || pendingTasks_.load(std::memory_order_relaxed) > 0;
        });
        lifecycleLock.unlock();

        std::function<void()> work;
        if (!popLocal(worker, work)) steal(worker, work);
        if (work) {
            try { work(); } catch (...) {}
        } else if (stopping_.load(std::memory_order_acquire) &&
                   pendingTasks_.load(std::memory_order_relaxed) == 0) {
            return;
        }
    }
}

void WorkStealingThreadPool::shutdown(bool immediate) {
    {
        std::lock_guard<std::mutex> lifecycleLock(lifecycleMutex_);
        accepting_.store(false, std::memory_order_release);
        stopping_.store(true, std::memory_order_release);
        if (immediate) {
            for (auto& queue : queues_) {
                std::lock_guard<std::mutex> queueLock(queue->mutex);
                for (auto& deq : queue->tasks) {
                    for (auto& item : deq) {
                        item.cancelled->store(true, std::memory_order_release);
                        item.cancel();
                    }
                    deq.clear();
                }
            }
            pendingTasks_.store(0, std::memory_order_release);
        }
    }
    cv_.notify_all();
    wait();
}

void WorkStealingThreadPool::wait() {
    if (!stopping_.load(std::memory_order_acquire)) shutdown(false);

    std::lock_guard<std::mutex> lock(shutdownMutex_);
    const std::thread::id self = std::this_thread::get_id();
    for (std::thread& worker : workers_) {
        if (worker.joinable() && worker.get_id() != self) worker.join();
    }
}

} // namespace astraqueue
