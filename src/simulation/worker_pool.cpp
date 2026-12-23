#include "worker_pool.h"
#include <algorithm>

namespace tfx::simulation {

worker_pool::worker_pool(unsigned int const participants) {
  // Leave room for the audio, driver and compositor threads.
  unsigned int constexpr automatic_limit{8};
  unsigned int const count{participants ? participants : std::clamp(std::thread::hardware_concurrency() * 2 / 3, 1u, automatic_limit)};
  for(unsigned int i{1}; i < count; ++i) threads.emplace_back([this]{work();});
}

worker_pool::~worker_pool() {
  {
    std::scoped_lock const guard{lock};
    stopping = true;
  }
  wake.notify_all();
  for(auto &thread : threads) thread.join();
}

void worker_pool::work() {
  uint64_t seen{0};
  std::unique_lock guard{lock};
  for(;;) {
    wake.wait(guard, [&]{return stopping || generation != seen;});
    if(stopping) return;
    seen = generation;
    if(!job) continue;                                                         // Woke after the others had finished this frame.
    auto const &task{*job};
    unsigned int const count{job_count};
    ++busy;
    guard.unlock();
    for(unsigned int index{next_job++}; index < count; index = next_job++) task(index);
    guard.lock();
    if(!--busy) idle.notify_one();
  }
}

void worker_pool::run(unsigned int const count, std::function<void(unsigned int)> const &task) {
  if(threads.empty() || count < 2) {
    for(unsigned int index{0}; index < count; ++index) task(index);
    return;
  }
  {
    std::scoped_lock const guard{lock};
    job = &task;
    job_count = count;
    next_job = 0;
    ++generation;
  }
  wake.notify_all();
  for(unsigned int index{next_job++}; index < count; index = next_job++) task(index);
  std::unique_lock guard{lock};
  job = nullptr;                                                               // Late threads must not start on a finished frame.
  idle.wait(guard, [&]{return !busy;});
}

} // namespace tfx::simulation
