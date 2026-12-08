#include "TaskScheduler.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono;

struct Row {
    std::string workload;
    std::string architecture;
    std::size_t workers;
    std::size_t tasks;
    double median;
    double mean;
    double minimum;
    double maximum;
    double throughput;
    double speedup;
    double efficiency;
};

std::atomic<std::uint64_t> sink{0};

void cpuWork(int iterations) {
    std::uint64_t value = 1;
    for (int i = 0; i < iterations; ++i) {
        value = (value * 1664525u + 1013904223u) ^ (value >> 7);
    }
    sink.fetch_add(value, std::memory_order_relaxed);
}

int iterationsFor(const std::string& workload, std::size_t i) {
    if (workload == "lightweight") return 1;
    if (workload == "small") return 50;
    if (workload == "medium") return 500;
    if (workload == "large") return 3000;
    if (workload == "mixed") return static_cast<int>(50 + (i % 4) * 700);
    if (workload == "uneven") return i % 20 == 0 ? 5000 : 20;
    if (workload == "submission-volume") return 1;
    return 100;
}

std::size_t taskCountFor(const std::string& workload) {
    if (workload == "submission-volume") return 30000;
    if (workload == "lightweight") return 10000;
    return 5000;
}

std::vector<double> runRepetitions(const std::string& workload,
                                   astraqueue::SchedulerArchitecture architecture,
                                   std::size_t workers,
                                   int repetitions,
                                   int warmups) {
    std::vector<double> timings;
    timings.reserve(repetitions);
    const std::size_t tasks = taskCountFor(workload);

    for (int run = -warmups; run < repetitions; ++run) {
        astraqueue::TaskScheduler scheduler(workers, architecture);
        std::vector<std::future<void>> futures;
        futures.reserve(tasks);
        const auto start = steady_clock::now();
        for (std::size_t i = 0; i < tasks; ++i) {
            const int iterations = iterationsFor(workload, i);
            futures.push_back(scheduler.submit([iterations] { cpuWork(iterations); }).future);
        }
        for (auto& future : futures) future.get();
        const double elapsed = duration<double>(steady_clock::now() - start).count();
        scheduler.shutdown();
        if (run >= 0) timings.push_back(elapsed);
    }
    return timings;
}

double runSingleThread(const std::string& workload) {
    const std::size_t tasks = taskCountFor(workload);
    const auto start = steady_clock::now();
    for (std::size_t i = 0; i < tasks; ++i) cpuWork(iterationsFor(workload, i));
    return duration<double>(steady_clock::now() - start).count();
}

Row summarize(const std::string& workload, const std::string& architecture,
              std::size_t workers, std::vector<double> timings,
              double baseline) {
    std::sort(timings.begin(), timings.end());
    const double median = timings[timings.size() / 2];
    const double mean = std::accumulate(timings.begin(), timings.end(), 0.0) / timings.size();
    const std::size_t tasks = taskCountFor(workload);
    const double throughput = tasks / median;
    const double speedup = baseline / median;
    const double efficiency = speedup / static_cast<double>(workers);
    return {workload, architecture, workers, tasks, median, mean,
            timings.front(), timings.back(), throughput, speedup, efficiency};
}

int main() {
    std::cout << "AstraQueue 2.0 Reliable Benchmark\n";
    const std::size_t hardware = std::max<std::size_t>(1, std::thread::hardware_concurrency());
    std::vector<std::size_t> workers = {1, 2, 4, 8, hardware};
    std::sort(workers.begin(), workers.end());
    workers.erase(std::unique(workers.begin(), workers.end()), workers.end());

    const std::vector<std::string> workloads = {
        "lightweight", "small", "medium", "large", "mixed", "uneven", "submission-volume"
    };

    std::vector<Row> rows;
    std::cout << "Hardware concurrency: " << hardware << "\nWarm-up: 2; measured repetitions: 5\n";

    for (const auto& workload : workloads) {
        double singleMedian = 0.0;
        std::vector<double> singleRuns;
        singleRuns.reserve(5);
        for (int i = 0; i < 7; ++i) {
            const double elapsed = runSingleThread(workload);
            if (i >= 2) singleRuns.push_back(elapsed);
        }
        std::sort(singleRuns.begin(), singleRuns.end());
        singleMedian = singleRuns[singleRuns.size() / 2];

        std::cout << "\nWorkload=" << workload << "\n";
        for (const auto& architecture : {astraqueue::SchedulerArchitecture::CENTRALIZED,
                                         astraqueue::SchedulerArchitecture::WORK_STEALING}) {
            const std::string name = architecture == astraqueue::SchedulerArchitecture::CENTRALIZED
                ? "centralized" : "work-stealing";
            for (std::size_t workerCount : workers) {
                auto timings = runRepetitions(workload, architecture, workerCount, 5, 2);
                Row row = summarize(workload, name, workerCount, timings, singleMedian);
                rows.push_back(row);
                std::cout << std::fixed << std::setprecision(6)
                          << "  " << name << " workers=" << workerCount
                          << " median=" << row.median << " s mean=" << row.mean
                          << " s min=" << row.minimum << " s max=" << row.maximum
                          << " throughput=" << row.throughput
                          << " speedup=" << row.speedup
                          << " efficiency=" << row.efficiency << "\n";
            }
        }
    }

    std::filesystem::create_directories("benchmarks/results");
    std::ofstream csv("benchmarks/results/benchmark_results.csv", std::ios::trunc);
    csv << "workload,architecture,workers,tasks,median_seconds,mean_seconds,min_seconds,max_seconds,throughput_tasks_per_second,speedup,efficiency\n";
    for (const auto& row : rows) {
        csv << row.workload << ',' << row.architecture << ',' << row.workers << ',' << row.tasks
            << ',' << row.median << ',' << row.mean << ',' << row.minimum << ',' << row.maximum
            << ',' << row.throughput << ',' << row.speedup << ',' << row.efficiency << '\n';
    }

    std::ofstream report("benchmarks/results/benchmark_report.md", std::ios::trunc);
    report << "# AstraQueue 2.0 Benchmark Report\n\n";
    report << "Hardware concurrency: " << hardware << "\n\n";
    report << "Method: warm-up 2 iterations, 5 measured repetitions, median/mean/min/max, direct single-thread reference.\n\n";
    report << "| Workload | Architecture | Workers | Median (s) | Mean (s) | Min (s) | Max (s) | Tasks/s | Speedup | Efficiency |\n";
    report << "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|\n";
    for (const auto& row : rows) {
        report << "| " << row.workload << " | " << row.architecture << " | " << row.workers
               << " | " << std::fixed << std::setprecision(6) << row.median
               << " | " << row.mean << " | " << row.minimum << " | " << row.maximum
               << " | " << row.throughput << " | " << row.speedup << " | " << row.efficiency << " |\n";
    }
    std::cout << "\nResults written to benchmarks/results/benchmark_results.csv and benchmark_report.md\n";
}
