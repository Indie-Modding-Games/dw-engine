#pragma once

#include "player_commands.hpp"

namespace dwe::app {

// What the buttons did since the last fishing frame: the presses wait for it.
struct FishingPresses {
  bool confirmPressed = false;
  bool confirmReleased = false;
  bool cancelPressed = false;
  bool cameraPressed = false;
  bool confirmDown = false;
  bool cameraDown = false;
  FishingButtons buttons;

  void latch(const FishingButtons& now) {
    confirmPressed = confirmPressed || (now.confirmDown && !confirmDown);
    confirmReleased = confirmReleased || (!now.confirmDown && confirmDown);
    cancelPressed = cancelPressed || now.cancelPressed;
    cameraPressed = cameraPressed || (now.cameraDown && !cameraDown);
    confirmDown = now.confirmDown;
    cameraDown = now.cameraDown;
    buttons = now;
  }
  // A fishing frame took them.
  void clear() {
    confirmPressed = false;
    confirmReleased = false;
    cancelPressed = false;
    cameraPressed = false;
  }
};

} // namespace dwe::app
