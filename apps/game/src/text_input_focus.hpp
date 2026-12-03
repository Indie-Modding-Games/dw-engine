#pragma once

#include <dwe/core/error.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/ui/ui.hpp>

#include <SDL3/SDL_events.h>

#include <optional>

namespace dwe::app {

// The device's own keyboard for a box that takes text (apps/docs/architecture/controls.md, «Touch
// controls»): open while the box is, brought back by a touch on the name's box after the player
// closed it, and kept clear of the field in use.
class TextInputFocus {
public:
  // A touch while the touch buttons are shown.
  void noteTouch(const SDL_Event& raw);
  // Once a frame; the window's answer to turning the keyboard on or off.
  core::Result<void> update(platform::Window& window, const ui::Ui& ui, bool takesText,
                            bool gamepadPlay);

private:
  // The name's box, in fractions of the window's height.
  static constexpr float NameBoxTop = 0.2F;
  static constexpr float NameBoxBottom = 0.4F;

  void followField(platform::Window& window, const ui::Ui& ui);

  bool wanted_ = false;
  bool reopen_ = false;
  std::optional<ui::Ui::Area> field_;
};

} // namespace dwe::app
