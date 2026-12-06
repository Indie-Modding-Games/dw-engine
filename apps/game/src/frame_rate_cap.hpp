#pragma once

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

// The launcher's frame limit and low power (launcher_choices/), on top of the graphics options'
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
