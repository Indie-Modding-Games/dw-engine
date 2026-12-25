#include "pause_box.hpp"

namespace dwe::app {

PauseStep PauseBox::tick(bool pressed, bool settings, bool allowed) {
  if (paused_ ? !pressed && !settings : !pressed || !allowed) {
    return {.paused = paused_};
  }
  // handlePause: PAUSE_STATE = (PAUSE_STATE + 1) & 1 on Start's edge.
  paused_ = !paused_;
  return {.paused = paused_, .opened = paused_, .closed = !paused_};
}

PauseStep PauseBox::focusLost(bool allowed) {
  if (paused_ || !allowed) {
    return {.paused = paused_};
  }
  paused_ = true;
  return {.paused = true, .opened = true};
}

} // namespace dwe::app
