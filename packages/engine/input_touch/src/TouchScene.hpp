#pragma once

#include <CoreMath.hpp>
#include <PlatformEvents.hpp>
#include <TouchAction.hpp>

#include <vector>

namespace dwe::input::touch {

// A button the game's own screen draws (the HUD's), in pixels of the window.
struct ScreenButton {
  glm::vec2 low{0.0F};
  glm::vec2 high{0.0F};
};

// What the game shows, which decides the controls on screen and where they sit.
struct TouchScene {
  TouchAction action = TouchAction::Praise;
  bool careShown = false;
  bool battle = false;
  bool menuOpen = false;
  // The screen on top has buttons of its own for fingers, the way back too: the controls over the
  // game step aside.
  bool ownButtons = false;
  // The pad buttons of the menu on screen; the controls keep the first MaxMenuActions.
  std::vector<platform::GamepadButton> menuActions;
  // The buttons shown where the stick can start: a finger on one presses it.
  std::vector<ScreenButton> screenButtons = {};
};

// The touch screen's own panel under the game (the two-screen layout): its menu, or its home.
struct TouchPanel {
  bool menu = false;
  bool home = false;
};

// How big and how opaque the controls are, from the settings.
struct TouchSizing {
  float scale = 1.0F;
  float opacity = 1.0F;
};

} // namespace dwe::input::touch
