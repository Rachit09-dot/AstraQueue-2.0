#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <stdexcept>

namespace astraqueue {

enum class TaskPriority : std::uint8_t { HIGH = 0, MEDIUM = 1, LOW = 2 };

enum class TaskStatus : std::uint8_t {
    PENDING,
    RUNNING,
    COMPLETED,
    FAILED,
    CANCELLED
};

using TaskId = std::uint64_t;
using Clock = std::chrono::steady_clock;
using Timestamp = std::chrono::time_point<Clock>;

struct TaskInfo {
    TaskId id{0};
    TaskPriority priority{TaskPriority::MEDIUM};
    TaskStatus status{TaskStatus::PENDING};
    Timestamp submittedAt{};
    Timestamp startedAt{};
    Timestamp completedAt{};
    Timestamp deadline{};
    std::chrono::nanoseconds waitingTime{0};
};

inline const char* toString(TaskPriority priority) noexcept {
    switch (priority) {
        case TaskPriority::HIGH: return "HIGH";
        case TaskPriority::MEDIUM: return "MEDIUM";
        case TaskPriority::LOW: return "LOW";
    }
    return "UNKNOWN";
}

inline bool isValidPriority(TaskPriority priority) noexcept {
    return priority == TaskPriority::HIGH || priority == TaskPriority::MEDIUM || priority == TaskPriority::LOW;
}

inline const char* toString(TaskStatus status) noexcept {
    switch (status) {
        case TaskStatus::PENDING: return "PENDING";
        case TaskStatus::RUNNING: return "RUNNING";
        case TaskStatus::COMPLETED: return "COMPLETED";
        case TaskStatus::FAILED: return "FAILED";
        case TaskStatus::CANCELLED: return "CANCELLED";
    }
    return "UNKNOWN";
}

class TaskCancelledException : public std::runtime_error {
public:
    explicit TaskCancelledException(TaskId id)
        : std::runtime_error("Task " + std::to_string(id) + " was cancelled") {}
};

class TaskDeadlineExceededException : public std::runtime_error {
public:
    explicit TaskDeadlineExceededException(TaskId id)
        : std::runtime_error("Task " + std::to_string(id) + " exceeded its deadline") {}
};

} // namespace astraqueue
