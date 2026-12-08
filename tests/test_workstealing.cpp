#include "TaskScheduler.h"
#include <atomic>
#include <iostream>
#include <vector>

extern int failures;
#define CHECK_WS(expr) do { if (!(expr)) { std::cerr << "FAIL: " #expr " at line " << __LINE__ << '\n'; ++failures; } } while (0)

void testWorkStealing() {
    astraqueue::TaskScheduler scheduler(8, astraqueue::SchedulerArchitecture::WORK_STEALING,
                                       std::chrono::milliseconds(50));
    CHECK_WS(scheduler.architecture() == astraqueue::SchedulerArchitecture::WORK_STEALING);

    std::atomic<std::uint64_t> sum{0};
    std::vector<std::future<void>> futures;
    for (int i = 0; i < 4000; ++i) {
        futures.push_back(scheduler.submit([&sum, i] { sum.fetch_add(static_cast<std::uint64_t>(i + 1), std::memory_order_relaxed); }).future);
    }
    for (auto& future : futures) future.get();

    const std::uint64_t expected = 4000ULL * 4001ULL / 2ULL;
    CHECK_WS(sum.load(std::memory_order_relaxed) == expected);
    CHECK_WS(scheduler.getMetrics().submitted == 4000);
    CHECK_WS(scheduler.getMetrics().completed == 4000);
    CHECK_WS(scheduler.getMetrics().failed == 0);
    CHECK_WS(scheduler.pendingTaskCount() == 0);
    scheduler.shutdown();
}
