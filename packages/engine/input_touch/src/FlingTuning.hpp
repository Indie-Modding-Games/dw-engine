#pragma once

#include "scroll/DragAnchor.hpp"
#include "scroll/SpeedWindow.hpp"

namespace dwe::input::touch {

// Speeds are pixels per second of the scroll offset; times are seconds.
struct FlingTuning {
  float dragThreshold;
  DragAnchor anchor;
  SpeedWindow speedWindow;
  float minSampleSeconds;
  float keptSpeed;
  float maxDragSpeed;
  float maxRestSeconds;
  float minFlingSpeed;
  float maxFlingSpeed;
  float decayPerSecond;
  float stopSpeed;
  bool stopAtEdge;
};

} // namespace dwe::input::touch
