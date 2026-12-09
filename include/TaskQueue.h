#pragma once

#include "Task.h"

#include <array>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <utility>
#include <chrono>
#include <stdexcept>
#include <functional>

namespace astraqueue {

template<typename T>
class TaskQueue {
public:
    void push(TaskPriority priority, T item) {
        std::lock_guard<std::mutex> lock(mutex_);
        queues_[priorityIndex(priority)].push_back(std::move(item));
        ++size_;
    }

    std::optional<T> pop() {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& queue : queues_) {
            if (!queue.empty()) {
                T item = std::move(queue.front());
                queue.pop_front();
                --size_;
                return item;
            }
        }
        return std::nullopt;
    }

    std::optional<T> popAged(std::chrono::nanoseconds agingThreshold) {
        if (agingThreshold < std::chrono::nanoseconds::zero()) throw std::invalid_argument("Aging threshold cannot be negative");
        std::lock_guard<std::mutex> lock(mutex_);
        const Timestamp now = Clock::now();
        for (std::size_t effective = 0; effective < 3; ++effective) {
            for (std::size_t original = 0; original < 3; ++original) {
                auto& queue = queues_[original];
                if (queue.empty()) continue;
                T& item = queue.front();
                std::size_t promoted = original;
                if constexpr (requires { item.priority; item.submittedAt; }) {
                    const auto waited = now - item.submittedAt;
                    if (item.priority == TaskPriority::MEDIUM && waited >= agingThreshold) promoted = 0;
                    if (item.priority == TaskPriority::LOW) {
                        const auto twiceThreshold = agingThreshold > std::chrono::nanoseconds::zero()
                            ? std::chrono::duration_cast<std::chrono::nanoseconds>(
                                  std::chrono::nanoseconds{agingThreshold.count() > (std::chrono::nanoseconds::max().count() / 2)
                                      ? std::chrono::nanoseconds::max().count()
                                      : agingThreshold.count() * 2})
                            : agingThreshold;
                        if (waited >= twiceThreshold) promoted = 0;
                        else if (waited >= agingThreshold) promoted = 1;
                    }
                }
                if (promoted == effective) {
                    T result = std::move(item);
                    queue.pop_front();
                    --size_;
                    return result;
                }
            }
        }
        return std::nullopt;
    }

    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return size_ == 0;
    }

    std::size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return size_;
    }

    void clear() {
        clearWith([](T&) {});
    }

    template<typename Callback>
    void clearWith(Callback&& callback) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& queue : queues_) {
            while (!queue.empty()) {
                callback(queue.front());
                queue.pop_front();
                --size_;
            }
        }
    }

private:
    static std::size_t priorityIndex(TaskPriority priority) noexcept {
        return static_cast<std::size_t>(priority);
    }

    mutable std::mutex mutex_;
    std::array<std::deque<T>, 3> queues_;
    std::size_t size_{0};
};

} // namespace astraqueue
