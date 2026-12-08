#include "TaskScheduler.h"
#include <atomic>
#include <iostream>
#include <vector>

extern int failures;
#define CHECK_AD(expr) do { if (!(expr)) { std::cerr << "FAIL: " #expr " at line " << __LINE__ << '\n'; ++failures; } } while (0)

void testAgingAndDeadlines() {
    astraqueue::TaskScheduler scheduler(1, astraqueue::SchedulerArchitecture::CENTRALIZED,
                                       std::chrono::nanoseconds(1));

    std::atomic<bool> blockerStarted{false};
    std::atomic<bool> releaseBlocker{false};
    auto blocker = scheduler.submit([&] {
        blockerStarted.store(true);
        while (!releaseBlocker.load()) std::this_thread::yield();
    });
    while (!blockerStarted.load()) std::this_thread::yield();

    std::mutex valuesMutex;
    std::vector<int> values;
    auto low = scheduler.submit([&] { std::lock_guard<std::mutex> lock(valuesMutex); values.push_back(1); }, astraqueue::TaskPriority::LOW);
    auto medium = scheduler.submit([&] { std::lock_guard<std::mutex> lock(valuesMutex); values.push_back(2); }, astraqueue::TaskPriority::MEDIUM);
    auto high = scheduler.submit([&] { std::lock_guard<std::mutex> lock(valuesMutex); values.push_back(3); }, astraqueue::TaskPriority::HIGH);

    releaseBlocker.store(true);
    blocker.future.get();
    low.future.get(); medium.future.get(); high.future.get();
    std::lock_guard<std::mutex> lock(valuesMutex);
    CHECK_AD(values.size() == 3);
    CHECK_AD(values[0] == 3);

    astraqueue::TaskScheduler deadlineScheduler(2);
    const auto deadline = astraqueue::Clock::now() - std::chrono::seconds(1);
    auto missed = deadlineScheduler.submitWithDeadline([] { return 7; }, deadline);
    bool caught = false;
    try { (void)missed.future.get(); } catch (const astraqueue::TaskDeadlineExceededException&) { caught = true; }
    CHECK_AD(caught);
    CHECK_AD(deadlineScheduler.getTaskInfo(missed.id).status == astraqueue::TaskStatus::FAILED);
    CHECK_AD(deadlineScheduler.getMetrics().failed == 1);
    deadlineScheduler.shutdown();
    scheduler.shutdown();
}
