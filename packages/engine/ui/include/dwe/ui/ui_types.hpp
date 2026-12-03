#pragma once

namespace dwe::ui {

// A place in the window's pixels.
struct ScreenArea {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
  [[nodiscard]] bool operator==(const ScreenArea&) const = default;
};

// The DS format's halves in pixels from the window's top (apps/docs/architecture/ui.md, «The DS
// format»); all zero when every screen fills the window.
struct ScreenSplit {
  int gameHeight = 0;
  int panelTop = 0;
  int panelHeight = 0;
};

} // namespace dwe::ui
