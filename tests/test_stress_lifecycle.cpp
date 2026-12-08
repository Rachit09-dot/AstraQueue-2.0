#include "TaskScheduler.h"
#include <atomic>
#include <thread>
#include <vector>

extern int failures;
#define CHECK_STRESS(expr) do { if (!(expr)) { ++failures; } } while (0)

void testStressLifecycle() {
    astraqueue::TaskScheduler scheduler(6, astraqueue::SchedulerArchitecture::WORK_STEALING);
    std::atomic<std::uint64_t> executions{0};
    std::vector<std::thread> producers;
    std::mutex futureMutex;
    std::vector<std::future<int>> futures;

    for (int p = 0; p < 12; ++p) {
        producers.emplace_back([&, p] {
            for (int i = 0; i < 150; ++i) {
                auto submission = scheduler.submit([&, p, i] {
                    executions.fetch_add(1, std::memory_order_relaxed);
                    return p * 1000 + i;
                }, static_cast<astraqueue::TaskPriority>(i % 3));
                std::lock_guard<std::mutex> lock(futureMutex);
                futures.push_back(std::move(submission.future));
            }
        });
    }
    for (auto& producer : producers) producer.join();

    for (auto& future : futures) CHECK_STRESS(future.get() >= 0);
    CHECK_STRESS(executions.load() == 1800);
    CHECK_STRESS(futures.size() == 1800);
    CHECK_STRESS(scheduler.getMetrics().submitted == 1800);
    CHECK_STRESS(scheduler.getMetrics().completed == 1800);

    std::vector<std::thread> shutdownThreads;
    for (int i = 0; i < 4; ++i) shutdownThreads.emplace_back([&] { scheduler.shutdown(); });
    for (auto& thread : shutdownThreads) thread.join();
    CHECK_STRESS(scheduler.pendingTaskCount() == 0);
}
