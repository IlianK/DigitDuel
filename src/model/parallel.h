#pragma once

#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

// Runs work(index) for every index from 0 to count - 1 on all processor cores
template <class Work>
void inParallel(int count, Work work) {
    const int cores = std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 1, std::max(count, 1));
    std::atomic<int> next{0};
    auto run = [&] {
        for (int i = next++; i < count; i = next++) work(i);
    };
    std::vector<std::thread> threads;
    for (int t = 1; t < cores; ++t) threads.emplace_back(run);
    run();
    for (std::thread& thread : threads) thread.join();
}
