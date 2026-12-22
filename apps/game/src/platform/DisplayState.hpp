#pragma once

namespace dwe::app {

// The menu's display settings, published to the UI so its pages show the current state.
struct DisplayState {
  bool fullscreen = false;
  double uiScale = 1.0;
  bool vsync = true;
};

} // namespace dwe::app
