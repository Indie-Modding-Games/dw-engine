#pragma once

#include <algorithm>

namespace dwe::app {

// How far the camera has backed off to show the whole map (render::MapView::setWhole): it goes
// there and comes back in a moment, slower at both ends.
class WholeView {
public:
  static constexpr double Seconds = 0.6;

  // Moves toward the whole map or back over `seconds` and returns the amount, from 0 to 1.
  float settle(bool whole, double seconds) {
    done_ = std::clamp(done_ + ((whole ? seconds : -seconds) / Seconds), 0.0, 1.0);
    return static_cast<float>(done_ * done_ * (3.0 - (2.0 * done_)));
  }
  // At once: a map just entered shows as it is.
  void reset() { done_ = 0.0; }

private:
  double done_ = 0.0;
};

} // namespace dwe::app
