#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

namespace dwe::core {

// Runs work(i) once for every i below count, on as many threads as the machine has up to
// maxThreads, the calling thread among them, and returns when every index is done. work must be
// safe to call from several threads at once.
template <typename Work>
void runInParallel(std::size_t count, unsigned maxThreads, const Work& work) {
  std::atomic<std::size_t> next{0};
  const auto worker = [&] {
    for (std::size_t i = next++; i < count; i = next++) {
      work(i);
    }
  };
  const unsigned threadCount = std::clamp(std::thread::hardware_concurrency(), 1U, maxThreads);
  std::vector<std::thread> threads;
  for (unsigned i = 1; i < threadCount; ++i) {
    threads.emplace_back(worker);
  }
  worker();
  for (auto& thread : threads) {
    thread.join();
  }
}

} // namespace dwe::core
