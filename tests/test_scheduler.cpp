#include "TaskScheduler.h"
#include <atomic>
#include <iostream>

extern int failures;

#define CHECK_LOCAL(expr) do { if (!(expr)) { std::cerr << "FAIL: " #expr " at line " << __LINE__ << '\n'; ++failures; } } while (0)

void testScheduler() {
    astraqueue::TaskScheduler scheduler(4);
    auto task = scheduler.submit([] { return 123; });
    CHECK_LOCAL(task.future.get() == 123);
    auto info = scheduler.getTaskInfo(task.id);
    CHECK_LOCAL(info.status == astraqueue::TaskStatus::COMPLETED);

    bool caught = false;
    auto failed = scheduler.submit([]() -> int { throw std::runtime_error("failure"); });
    try { failed.future.get(); } catch (const std::runtime_error&) { caught = true; }
    CHECK_LOCAL(caught);
    CHECK_LOCAL(scheduler.getMetrics().failed == 1);

    astraqueue::TaskScheduler cancellationScheduler(1);
    std::atomic<bool> blockerStarted{false};
    std::atomic<bool> releaseBlocker{false};
    auto blocker = cancellationScheduler.submit([&] {
        blockerStarted.store(true);
        while (!releaseBlocker.load()) std::this_thread::yield();
    });
    while (!blockerStarted.load()) std::this_thread::yield();
    auto cancellation = cancellationScheduler.submit([] { return 1; });
    CHECK_LOCAL(cancellationScheduler.cancelTask(cancellation.id) == true);
    releaseBlocker.store(true);
    blocker.future.get();
    try { cancellation.future.get(); } catch (const astraqueue::TaskCancelledException&) {}
    CHECK_LOCAL(cancellationScheduler.getTaskInfo(cancellation.id).status == astraqueue::TaskStatus::CANCELLED);
    cancellationScheduler.shutdown();

    astraqueue::TaskScheduler immediateScheduler(1);
    std::atomic<bool> immediateBlockerStarted{false};
    std::atomic<bool> releaseImmediateBlocker{false};
    auto immediateBlocker = immediateScheduler.submit([&] {
        immediateBlockerStarted.store(true);
        while (!releaseImmediateBlocker.load()) std::this_thread::yield();
    });
    while (!immediateBlockerStarted.load()) std::this_thread::yield();
    auto immediateCancelled = immediateScheduler.submit([] { return 99; });
    std::thread immediateShutdownThread([&] { immediateScheduler.shutdown(true); });
    while (immediateScheduler.getTaskInfo(immediateCancelled.id).status == astraqueue::TaskStatus::PENDING) {
        std::this_thread::yield();
    }
    releaseImmediateBlocker.store(true);
    immediateShutdownThread.join();
    immediateBlocker.future.get();
    bool immediateCaught = false;
    try { (void)immediateCancelled.future.get(); }
    catch (const astraqueue::TaskCancelledException&) { immediateCaught = true; }
    CHECK_LOCAL(immediateCaught);
    CHECK_LOCAL(immediateScheduler.getTaskInfo(immediateCancelled.id).status == astraqueue::TaskStatus::CANCELLED);

    scheduler.shutdown();
    bool rejected = false;
    try { (void)scheduler.submit([] { return 1; }); }
    catch (const std::runtime_error&) { rejected = true; }
    CHECK_LOCAL(rejected);
}
