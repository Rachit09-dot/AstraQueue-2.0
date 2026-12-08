#include "TaskScheduler.h"
#include <atomic>
#include <thread>
#include <vector>

extern int failures;
#define CHECK_LOCAL(expr) do { if (!(expr)) { ++failures; } } while (0)

void testConcurrency() {
    astraqueue::TaskScheduler scheduler(8);
    std::atomic<std::size_t> submitted{0};
    std::vector<std::thread> producers;
    std::vector<std::future<int>> futures;
    std::mutex futuresMutex;

    for (int p = 0; p < 8; ++p) {
        producers.emplace_back([&, p] {
            for (int i = 0; i < 100; ++i) {
                auto submission = scheduler.submit([p, i] { return p * 100 + i; });
                ++submitted;
                std::lock_guard<std::mutex> lock(futuresMutex);
                futures.push_back(std::move(submission.future));
            }
        });
    }
    for (auto& producer : producers) producer.join();

    std::size_t count = 0;
    for (auto& future : futures) { CHECK_LOCAL(future.get() >= 0); ++count; }
    CHECK_LOCAL(submitted == 800);
    CHECK_LOCAL(count == 800);
    CHECK_LOCAL(scheduler.getMetrics().completed == 800);
    scheduler.shutdown();
}
