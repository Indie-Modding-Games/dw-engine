#pragma once

#include <cstdint>
#include <deque>
#include <functional>

namespace dwe::rhi {

// What was released while the GPU may still use it, each with the number of the last frame that
// may, destroyed once that frame is done.
class RetireQueue {
public:
  void retire(std::uint64_t lastFrame, std::function<void()> destroy);
  // Destroys everything the frames up to `completedFrame` were the last to use.
  void destroyUpTo(std::uint64_t completedFrame);

private:
  struct Retired {
    std::uint64_t lastFrame;
    std::function<void()> destroy;
  };

  std::deque<Retired> retired_;
};

} // namespace dwe::rhi
