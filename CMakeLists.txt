cmake_minimum_required(VERSION 3.16)
project(AstraQueue VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

include(CTest)

option(ASTRAQUEUE_ENABLE_ASAN "Enable AddressSanitizer for supported compilers" OFF)
option(ASTRAQUEUE_ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer for GCC/Clang" OFF)
option(ASTRAQUEUE_ENABLE_TSAN "Enable ThreadSanitizer for GCC/Clang" OFF)

add_library(astraqueue
    src/TaskQueue.cpp
    src/ThreadPool.cpp
    src/TaskScheduler.cpp
    src/Metrics.cpp
    src/Logger.cpp
    src/WorkStealingThreadPool.cpp
)
target_include_directories(astraqueue PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
if(MSVC)
    target_compile_options(astraqueue PRIVATE /W4 /permissive-)
else()
    target_compile_options(astraqueue PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(astraqueue_demo examples/basic_example.cpp)
target_link_libraries(astraqueue_demo PRIVATE astraqueue)

add_executable(astraqueue_benchmark benchmarks/benchmark.cpp)
target_link_libraries(astraqueue_benchmark PRIVATE astraqueue)

add_executable(astraqueue_priority_example examples/priority_example.cpp)
target_link_libraries(astraqueue_priority_example PRIVATE astraqueue)

add_executable(astraqueue_benchmark_example examples/benchmark_example.cpp)
target_link_libraries(astraqueue_benchmark_example PRIVATE astraqueue)

add_executable(astraqueue_tests
    tests/test_threadpool.cpp
    tests/test_scheduler.cpp
    tests/test_priority.cpp
    tests/test_concurrency.cpp
    tests/test_shutdown.cpp
    tests/test_workstealing.cpp
    tests/test_aging_deadlines.cpp
    tests/test_stress_lifecycle.cpp
)
target_link_libraries(astraqueue_tests PRIVATE astraqueue)

if(ASTRAQUEUE_ENABLE_ASAN)
    if(MSVC)
        add_compile_options(/fsanitize=address)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address)
    endif()
endif()
if(ASTRAQUEUE_ENABLE_UBSAN AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-fsanitize=undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=undefined)
endif()
if(ASTRAQUEUE_ENABLE_TSAN AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
    add_link_options(-fsanitize=thread)
endif()

enable_testing()
add_test(NAME AstraQueueTests COMMAND astraqueue_tests)
