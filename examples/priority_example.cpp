#include "TaskScheduler.h"
#include <iostream>

int main() {
    astraqueue::TaskScheduler scheduler(1);
    scheduler.submit([]{}, astraqueue::TaskPriority::LOW);
    scheduler.submit([]{}, astraqueue::TaskPriority::MEDIUM);
    scheduler.submit([]{}, astraqueue::TaskPriority::HIGH);
    scheduler.shutdown();
    std::cout << "Priority demo completed\n";
}
