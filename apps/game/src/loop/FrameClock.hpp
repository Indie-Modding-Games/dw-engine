#pragma once

#include <dwe/core/fixed_step.hpp>
#include <dwe/platform/platform.hpp>

#include "common.hpp"

namespace dwe::app {

// The loop's clock: the fixed ticks the frame's time pays for, and the frames per second.
class FrameClock {
public:
  explicit FrameClock(const platform::Platform& platform)
      : platform_{platform}, previous_{platform.nowSeconds()} {}

  // A load or a scene build is not game time: the next frame must not run it as a burst of ticks.
  void restart() {
    step_.reset();
    previous_ = platform_.nowSeconds();
  }
  // The seconds since the last frame; counts the frame for the frames per second.
  [[nodiscard]] double lap(double now) {
    const double seconds = now - previous_;
    previous_ = now;
    fps_.frame(now);
    return seconds;
  }
  [[nodiscard]] core::FixedStep& step() { return step_; }
  [[nodiscard]] const FpsCounter& fps() const { return fps_; }

private:
  const platform::Platform& platform_;
  core::FixedStep step_{TickSeconds, MaxFrameSeconds};
  FpsCounter fps_;
  double previous_;
};

} // namespace dwe::app
