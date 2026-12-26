#pragma once

#include <PlatformWindow.hpp>
#include <Ui.hpp>

#include <optional>
#include <string_view>

namespace dwe::app {

// How far the screen's cut-outs and the system's bars reach into the window
// (apps/docs/modules/engine/input_touch.md, «The safe area»): the touch buttons and the HUD stay
// clear of them.
class SafeArea {
public:
  // This frame's insets: the system's, or the made-up ones.
  void measure(const platform::Window& window);
  [[nodiscard]] const platform::SafeInsets& insets() const { return insets_; }
  // Tells the UI (safe_area.*). In the DS format the game's half does not reach the bottom.
  void publish(ui::Ui& ui, bool dsOpen) const;
  // Made-up insets in pixels, "left top right bottom", for tests; any other text goes back to the
  // system's.
  void pretend(std::string_view sides);

private:
  platform::SafeInsets insets_;
  std::optional<platform::SafeInsets> pretended_;
};

} // namespace dwe::app
