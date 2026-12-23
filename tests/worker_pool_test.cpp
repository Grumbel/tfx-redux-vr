#include <atomic>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "simulation/worker_pool.h"

int main() try {
  for(unsigned int const participants : {1u, 2u, 7u}) {
    tfx::simulation::worker_pool pool{participants};
    if(pool.participants() != participants) throw std::runtime_error{"the pool ignored its thread count"};
    // Many short frames expose a late thread joining the next frame's work.
    for(unsigned int frame{0}; frame != 3000; ++frame) {
      unsigned int const count{frame % 23};
      std::vector<unsigned int> results(count);                                // Freed every frame, and written without locks.
      std::atomic<unsigned int> calls{0};
      pool.run(count, [&](unsigned int const index){
        results[index] += frame + index;
        ++calls;
      });
      if(calls != count) throw std::runtime_error{"a job was lost or repeated"};
      for(unsigned int index{0}; index != count; ++index) {
        if(results[index] != frame + index) throw std::runtime_error{"a job was unfinished when run() returned"};
      }
    }
  }
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
