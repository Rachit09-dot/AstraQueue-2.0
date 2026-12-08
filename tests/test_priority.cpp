#include "TaskQueue.h"
#include <iostream>

extern int failures;
#define CHECK_LOCAL(expr) do { if (!(expr)) { std::cerr << "FAIL: " #expr " at line " << __LINE__ << '\n'; ++failures; } } while (0)

void testPriority() {
    astraqueue::TaskQueue<int> queue;
    queue.push(astraqueue::TaskPriority::LOW, 3);
    queue.push(astraqueue::TaskPriority::MEDIUM, 2);
    queue.push(astraqueue::TaskPriority::HIGH, 1);
    queue.push(astraqueue::TaskPriority::HIGH, 4);

    CHECK_LOCAL(queue.pop().value_or(-1) == 1);
    CHECK_LOCAL(queue.pop().value_or(-1) == 4);
    CHECK_LOCAL(queue.pop().value_or(-1) == 2);
    CHECK_LOCAL(queue.pop().value_or(-1) == 3);
    CHECK_LOCAL(queue.empty());
}
