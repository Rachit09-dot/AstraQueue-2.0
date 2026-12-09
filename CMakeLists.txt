cmake_minimum_required(VERSION 3.16)
project(AstraQueue VERSION 2.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)

option(ASTRAQUEUE_ENABLE_ASAN "Enable AddressSanitizer for supported compilers" OFF)
option(ASTRAQUEUE_ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer for GCC/Clang" OFF)
option(ASTRAQUEUE_ENABLE_TSAN "Enable ThreadSanitizer for GCC/Clang/Linux" OFF)

if(ASTRAQUEUE_ENABLE_TSAN AND (ASTRAQUEUE_ENABLE_ASAN OR ASTRAQUEUE_ENABLE_UBSAN))
    message(FATAL_ERROR "ThreadSanitizer cannot be combined with ASan or UBSan")
endif()

add_library(astraqueue_project_options INTERFACE)
target_compile_features(astraqueue_project_options INTERFACE cxx_std_20)
if(MSVC)
    target_compile_options(astraqueue_project_options INTERFACE /W4 /permissive-)
else()
    target_compile_options(astraqueue_project_options INTERFACE -Wall -Wextra -Wpedantic)
endif()

if(ASTRAQUEUE_ENABLE_ASAN)
    if(MSVC)
        target_compile_options(astraqueue_project_options INTERFACE /fsanitize=address /Zi)
        target_link_options(astraqueue_project_options INTERFACE /INCREMENTAL:NO)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(astraqueue_project_options INTERFACE -fsanitize=address -fno-omit-frame-pointer)
        target_link_options(astraqueue_project_options INTERFACE -fsanitize=address)
    else()
        message(FATAL_ERROR "AddressSanitizer is unsupported by this compiler")
    endif()
endif()

if(ASTRAQUEUE_ENABLE_UBSAN)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
        target_compile_options(astraqueue_project_options INTERFACE -fsanitize=undefined -fno-omit-frame-pointer)
        target_link_options(astraqueue_project_options INTERFACE -fsanitize=undefined)
    else()
        message(FATAL_ERROR "UndefinedBehaviorSanitizer is only supported by GCC/Clang on this CMake platform")
    endif()
endif()

if(ASTRAQUEUE_ENABLE_TSAN)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_compile_options(astraqueue_project_options INTERFACE -fsanitize=thread -fno-omit-frame-pointer)
        target_link_options(astraqueue_project_options INTERFACE -fsanitize=thread)
    else()
        message(FATAL_ERROR "ThreadSanitizer is supported only with GCC/Clang on Linux")
    endif()
endif()

add_library(astraqueue
    src/TaskQueue.cpp
    src/ThreadPool.cpp
    src/TaskScheduler.cpp
    src/Metrics.cpp
    src/Logger.cpp
    src/WorkStealingThreadPool.cpp
)
target_include_directories(astraqueue PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(astraqueue PUBLIC astraqueue_project_options)

add_executable(astraqueue_demo examples/basic_example.cpp)
target_link_libraries(astraqueue_demo PRIVATE astraqueue astraqueue_project_options)

add_executable(astraqueue_benchmark benchmarks/benchmark.cpp)
target_link_libraries(astraqueue_benchmark PRIVATE astraqueue astraqueue_project_options)

add_executable(astraqueue_priority_example examples/priority_example.cpp)
target_link_libraries(astraqueue_priority_example PRIVATE astraqueue astraqueue_project_options)

add_executable(astraqueue_benchmark_example examples/benchmark_example.cpp)
target_link_libraries(astraqueue_benchmark_example PRIVATE astraqueue astraqueue_project_options)

add_executable(astraqueue_tests
    tests/test_threadpool.cpp
    tests/test_scheduler.cpp
    tests/test_priority.cpp
    tests/test_concurrency.cpp
    tests/test_shutdown.cpp
    tests/test_workstealing.cpp
    tests/test_aging_deadlines.cpp
    tests/test_stress_lifecycle.cpp
    tests/test_edge_cases.cpp
)
target_link_libraries(astraqueue_tests PRIVATE astraqueue astraqueue_project_options)

enable_testing()
add_test(NAME AstraQueueTests COMMAND astraqueue_tests)
