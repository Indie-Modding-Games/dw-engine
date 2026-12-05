#pragma once

#include <cstdint>

namespace dwe::game::story::runner {

// The engine ticks of a frame of the original: the story runs one frame every ticksPerFrame ticks.
class FrameClock {
public:
  explicit FrameClock(std::uint32_t ticksPerFrame) : ticksPerFrame_{ticksPerFrame} {}

  // One engine tick; true when a frame of the original runs on it.
  bool tick() {
    ++ticksIntoFrame_;
    if (ticksIntoFrame_ < ticksPerFrame_) {
      return false;
    }
    ticksIntoFrame_ = 0;
    return true;
  }
  // Whether the next tick() runs a frame of the original.
  [[nodiscard]] bool runsNextTick() const { return ticksIntoFrame_ + 1 >= ticksPerFrame_; }

private:
  std::uint32_t ticksPerFrame_;
  std::uint32_t ticksIntoFrame_ = 0;
};

} // namespace dwe::game::story::runner
