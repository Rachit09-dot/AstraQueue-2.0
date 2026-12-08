#include "ThreadPool.h"
#include <atomic>
#include <iostream>

extern int failures;
#define CHECK_LOCAL(expr) do { if (!(expr)) { std::cerr << "FAIL: " #expr " at line " << __LINE__ << '\n'; ++failures; } } while (0)

void testShutdown() {
    {
        astraqueue::ThreadPool destructorScope(2);
        (void)destructorScope.submit(astraqueue::TaskPriority::MEDIUM, [] {});
    }

    astraqueue::ThreadPool pool(2);
    std::atomic<int> value{0};
    auto a = pool.submit(astraqueue::TaskPriority::MEDIUM, [&] { ++value; });
    auto b = pool.submit(astraqueue::TaskPriority::MEDIUM, [&] { ++value; });
    pool.shutdown();
    pool.shutdown();
    pool.wait();
    pool.shutdown();
    a.get(); b.get();
    CHECK_LOCAL(value == 2);

    astraqueue::ThreadPool immediate(2);
    std::atomic<int> immediateValue{0};
    auto immediateA = immediate.submit(astraqueue::TaskPriority::LOW, [&] { ++immediateValue; });
    immediate.shutdown(true);
    immediate.wait();
    bool immediateRejected = false;
    try { immediate.submit(astraqueue::TaskPriority::HIGH, [] {}); }
    catch (const std::runtime_error&) { immediateRejected = true; }
    CHECK_LOCAL(immediateRejected);
}
