#pragma once

#include "user_settings.hpp"

namespace dwe::app {

// The launcher's frame limit and low power (launcher_screen.hpp), on top of the graphics options'
// own: the frame limiter keeps the stricter of the two.
class FrameRateCap {
public:
  explicit FrameRateCap(const UserSettings& settings);

  // Frames per second for FrameLimiter::wait; 0 for none.
  [[nodiscard]] int limit(int graphicsLimit) const;

private:
  int launcherLimit_;
};

} // namespace dwe::app
