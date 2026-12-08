#include "ThreadPool.h"

namespace astraqueue {

ThreadPool::ThreadPool(std::size_t workerCount, std::chrono::nanoseconds agingThreshold)
    : agingThreshold_(agingThreshold) {
    if (workerCount == 0) {
        workerCount = std::thread::hardware_concurrency();
        if (workerCount == 0) workerCount = 1;
    }
    workers_.reserve(workerCount);
    for (std::size_t i = 0; i < workerCount; ++i) {
        workers_.emplace_back([this] { workerLoop(); });
    }
}

ThreadPool::~ThreadPool() {
    shutdown(true);
}

void ThreadPool::shutdown(bool immediate) {
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        accepting_.store(false, std::memory_order_release);
        stopping_.store(true, std::memory_order_release);
        if (immediate) queue_.clear();
    }
    cv_.notify_all();
    wait();
}

void ThreadPool::wait() {
    std::lock_guard<std::mutex> lock(shutdownMutex_);
    for (std::thread& worker : workers_) {
        if (worker.joinable()) worker.join();
    }
}

std::size_t ThreadPool::pendingTaskCount() const { return queue_.size(); }

void ThreadPool::workerLoop() {
    for (;;) {
        std::function<void()> work;
        {
            std::unique_lock<std::mutex> lock(queueMutex_);
            cv_.wait(lock, [this] {
                return stopping_.load(std::memory_order_acquire) || !queue_.empty();
            });

            auto item = queue_.popAged(agingThreshold_);
            if (item) {
                work = std::move(item->function);
            } else if (stopping_.load(std::memory_order_acquire)) {
                return;
            } else {
                continue;
            }
        }

        try {
            work();
        } catch (...) {
            // Exception is captured by packaged_task. This guard protects
            // the worker lifecycle for unexpected exceptions in wrappers.
        }
    }
}

} // namespace astraqueue
