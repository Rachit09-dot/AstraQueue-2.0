#include "TaskScheduler.h"

#include <iostream>
#include <thread>
#include <string>
#include <stdexcept>

int main(int argc, char** argv) {
    astraqueue::SchedulerArchitecture architecture = astraqueue::SchedulerArchitecture::CENTRALIZED;
    std::size_t workerCount = 4;
    if (argc > 1) {
        std::string mode = argv[1];
        if (mode == "stealing" || mode == "work-stealing") architecture = astraqueue::SchedulerArchitecture::WORK_STEALING;
    }
    std::cout << "AstraQueue - High-Performance Multithreaded Task Scheduler\n";
    std::cout << "Hardware threads: " << std::thread::hardware_concurrency() << '\n';

    std::cout << "AstraQueue 3.0 | Architecture: "
              << (architecture == astraqueue::SchedulerArchitecture::WORK_STEALING ? "Work Stealing" : "Centralized") << '\n';
    std::cout << "Configured workers: " << workerCount << '\n';
    astraqueue::TaskScheduler scheduler(workerCount, architecture);
    auto high = scheduler.submit([] { return 42; }, astraqueue::TaskPriority::HIGH);
    auto medium = scheduler.submit([] { std::this_thread::sleep_for(std::chrono::milliseconds(10)); return std::string("medium"); }, astraqueue::TaskPriority::MEDIUM);
    auto low = scheduler.submit([] { return 3.14; }, astraqueue::TaskPriority::LOW);

    std::cout << "Submitted task IDs: " << high.id << ", " << medium.id << ", " << low.id << '\n';
    std::cout << "High result: " << high.future.get() << '\n';
    std::cout << "Medium result: " << medium.future.get() << '\n';
    std::cout << "Low result: " << low.future.get() << '\n';

    auto failedTask = scheduler.submit([]() -> int { throw std::runtime_error("demonstration failure"); });
    try { (void)failedTask.future.get(); } catch (const std::runtime_error& error) {
        std::cout << "Failed task " << failedTask.id << ": " << error.what() << '\n';
    }

    auto cancelledTask = scheduler.submit([] { std::this_thread::sleep_for(std::chrono::milliseconds(100)); return 99; });
    if (scheduler.cancelTask(cancelledTask.id)) {
        try { (void)cancelledTask.future.get(); } catch (const astraqueue::TaskCancelledException&) {
            std::cout << "Cancelled task " << cancelledTask.id << '\n';
        }
    }

    auto metrics = scheduler.getMetrics();
    std::cout << "Completed: " << metrics.completed << ", Failed: " << metrics.failed
              << ", Cancelled: " << metrics.cancelled
              << ", Throughput: " << metrics.throughputPerSecond << " tasks/s\n";
    scheduler.shutdown();
}
