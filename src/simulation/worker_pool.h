#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace tfx::simulation {

// Runs independent jobs of one frame on persistent threads. The caller takes
// part as well, and run() returns only when every job has finished.
class worker_pool {
private:
  std::vector<std::thread> threads;
  std::mutex lock;
  std::condition_variable wake;
  std::condition_variable idle;
  std::function<void(unsigned int)> const *job{nullptr};                       // Borrowed while run() is active.
  unsigned int job_count{0};
  std::atomic<unsigned int> next_job{0};
  unsigned int busy{0};
  uint64_t generation{0};
  bool stopping{false};
  void work();

public:
  // Zero picks a count for this computer; one runs every job on the caller.
  explicit worker_pool(unsigned int participants = 0);
  ~worker_pool();
  worker_pool(worker_pool const &) = delete;
  worker_pool &operator=(worker_pool const &) = delete;
  unsigned int participants() const {
    return static_cast<unsigned int>(threads.size()) + 1;
  }
  // Jobs must not throw.
  void run(unsigned int count, std::function<void(unsigned int)> const &task);
};

} // namespace tfx::simulation
