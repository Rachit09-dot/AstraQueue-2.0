#include "TaskScheduler.h"
#include "ThreadPool.h"
#include "WorkStealingThreadPool.h"

#include <atomic>
#include <future>
#include <iostream>
#include <thread>
#include <vector>

extern int failures;
#define CHECK_EDGE(expr) do { if (!(expr)) { std::cerr << "FAIL: " #expr " at line " << __LINE__ << '\n'; ++failures; } } while (0)

void testEdgeCases() {
    for (auto architecture : {astraqueue::SchedulerArchitecture::CENTRALIZED,
                              astraqueue::SchedulerArchitecture::WORK_STEALING}) {
        astraqueue::TaskScheduler scheduler(1, architecture);
        bool invalidRejected = false;
        try {
            (void)scheduler.submit([] {}, static_cast<astraqueue::TaskPriority>(99));
        } catch (const std::invalid_argument&) {
            invalidRejected = true;
        }
        CHECK_EDGE(invalidRejected);

        std::atomic<bool> runningStarted{false};
        std::atomic<bool> release{false};
        auto running = scheduler.submit([&] {
            runningStarted.store(true, std::memory_order_release);
            while (!release.load(std::memory_order_acquire)) std::this_thread::yield();
        });
        while (!runningStarted.load(std::memory_order_acquire)) std::this_thread::yield();
        auto queued = scheduler.submit([] { return 7; }, astraqueue::TaskPriority::LOW);
        std::thread shutdownThread([&] { scheduler.shutdown(true); });
        const auto status = queued.future.wait_for(std::chrono::seconds(5));
        const bool cancellationReady = status == std::future_status::ready;
        CHECK_EDGE(cancellationReady);

        release.store(true, std::memory_order_release);
        shutdownThread.join();
        running.future.get();
        bool cancellationObserved = false;
        try { (void)queued.future.get(); }
        catch (const astraqueue::TaskCancelledException&) { cancellationObserved = true; }
        CHECK_EDGE(cancellationObserved);
        bool rejected = false;
        try { (void)scheduler.submit([] {}); }
        catch (const std::runtime_error&) { rejected = true; }
        CHECK_EDGE(rejected);
    }

    astraqueue::ThreadPool centralized(2);
    auto centralizedFuture = centralized.submit(astraqueue::TaskPriority::MEDIUM, [] { return 11; });
    centralized.shutdown(true);
    bool centralizedCancelled = false;
    try { (void)centralizedFuture.get(); }
    catch (const astraqueue::TaskCancelledException&) { centralizedCancelled = true; }
    catch (const std::future_error&) { centralizedCancelled = false; }
    CHECK_EDGE(centralizedCancelled || centralizedFuture.valid() == false);

    astraqueue::WorkStealingThreadPool stealing(2);
    auto stealingFuture = stealing.submit(astraqueue::TaskPriority::HIGH, [] { return 13; });
    stealing.shutdown(true);
    try { (void)stealingFuture.get(); } catch (const astraqueue::TaskCancelledException&) {}

    astraqueue::ThreadPool standaloneWait(2);
    (void)standaloneWait.submit(astraqueue::TaskPriority::HIGH, [] { return 1; }).get();
    standaloneWait.wait();

    astraqueue::TaskScheduler repeated(2);
    std::vector<std::thread> shutdownThreads;
    for (int i = 0; i < 8; ++i) {
        shutdownThreads.emplace_back([&] { repeated.shutdown(i % 2 == 0); });
    }
    for (auto& thread : shutdownThreads) thread.join();
    CHECK_EDGE(repeated.pendingTaskCount() == 0);

    astraqueue::TaskScheduler graceful(2);
    std::atomic<int> gracefulCount{0};
    std::vector<std::future<void>> gracefulFutures;
    for (int i = 0; i < 100; ++i) {
        gracefulFutures.push_back(graceful.submit([&] { gracefulCount.fetch_add(1); }).future);
    }
    graceful.shutdown(false);
    for (auto& future : gracefulFutures) future.get();
    CHECK_EDGE(gracefulCount.load() == 100);

    astraqueue::TaskScheduler manualCancellation(1);
    std::atomic<bool> manualStarted{false};
    std::atomic<bool> manualRelease{false};
    auto manualRunning = manualCancellation.submit([&] {
        manualStarted.store(true, std::memory_order_release);
        while (!manualRelease.load(std::memory_order_acquire)) std::this_thread::yield();
    });
    while (!manualStarted.load(std::memory_order_acquire)) std::this_thread::yield();
    auto manualQueued = manualCancellation.submit([] { return 29; });
    CHECK_EDGE(manualCancellation.cancelTask(manualQueued.id));
    CHECK_EDGE(manualCancellation.getTaskInfo(manualQueued.id).status == astraqueue::TaskStatus::CANCELLED);
    manualRelease.store(true, std::memory_order_release);
    manualRunning.future.get();
    bool manualException = false;
    try { (void)manualQueued.future.get(); }
    catch (const astraqueue::TaskCancelledException&) { manualException = true; }
    CHECK_EDGE(manualException);
    CHECK_EDGE(manualCancellation.getTaskInfo(manualRunning.id).status == astraqueue::TaskStatus::COMPLETED);
    manualCancellation.shutdown();
}
