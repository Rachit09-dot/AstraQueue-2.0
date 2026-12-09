#include "ThreadPool.h"
#include "TaskScheduler.h"

#include <atomic>
#include <iostream>
#include <stdexcept>
#include <string>

#define CHECK_TRUE(expr) do { if (!(expr)) { std::cerr << "FAIL: " #expr " at line " << __LINE__ << '\n'; ++failures; } } while (0)

void testScheduler();
void testPriority();
void testConcurrency();
void testShutdown();
void testWorkStealing();
void testAgingAndDeadlines();
void testStressLifecycle();
void testEdgeCases();

int failures = 0;

int main(int argc, char* argv[]) {
    const std::string filter = argc > 1 ? argv[1] : "";
    const auto run = [&](const char* name, auto fn) {
        if (filter.empty() || filter == name) fn();
    };

    if (filter.empty() || filter == "threadpool") {
        astraqueue::ThreadPool pool(4);
        CHECK_TRUE(pool.workerCount() == 4);
        auto value = pool.submit(astraqueue::TaskPriority::MEDIUM, [] { return 21 * 2; });
        CHECK_TRUE(value.get() == 42);

        auto voidTask = pool.submit(astraqueue::TaskPriority::LOW, [] {});
        voidTask.get();

        bool caught = false;
        try {
            pool.submit(astraqueue::TaskPriority::HIGH, [] { throw std::runtime_error("expected"); }).get();
        } catch (const std::runtime_error&) { caught = true; }
        CHECK_TRUE(caught);
        pool.shutdown();
        pool.wait();

        bool rejected = false;
        try { pool.submit(astraqueue::TaskPriority::HIGH, [] {}); }
        catch (const std::runtime_error&) { rejected = true; }
        CHECK_TRUE(rejected);
    }

    run("scheduler", testScheduler);
    run("priority", testPriority);
    run("concurrency", testConcurrency);
    run("shutdown", testShutdown);
    run("workstealing", testWorkStealing);
    run("aging", testAgingAndDeadlines);
    run("stress", testStressLifecycle);
    run("edge", testEdgeCases);

    if (failures == 0) std::cout << "All AstraQueue tests passed\n";
    else std::cerr << failures << " AstraQueue test failure(s)\n";
    return failures == 0 ? 0 : 1;
}
