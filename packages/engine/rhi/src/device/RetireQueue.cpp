#include "device/RetireQueue.hpp"

#include <utility>

namespace dwe::rhi {

void RetireQueue::retire(std::uint64_t lastFrame, std::function<void()> destroy) {
  retired_.push_back(Retired{.lastFrame = lastFrame, .destroy = std::move(destroy)});
}

void RetireQueue::destroyUpTo(std::uint64_t completedFrame) {
  while (!retired_.empty() && retired_.front().lastFrame <= completedFrame) {
    // Popped before running, so a destroy function may retire more.
    const std::function<void()> destroy = std::move(retired_.front().destroy);
    retired_.pop_front();
    destroy();
  }
}

} // namespace dwe::rhi
