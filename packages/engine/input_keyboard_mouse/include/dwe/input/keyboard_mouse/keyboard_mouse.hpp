#pragma once

#include <dwe/input/keyboard_mouse/key_binding.hpp>
#include <dwe/input/keyboard_mouse/mouse_binding.hpp>
#include <dwe/platform/events.hpp>

#include <array>
#include <optional>
#include <unordered_set>

namespace dwe::input::keyboard_mouse {

// The keys and mouse buttons held, and where the pointer is.
class KeyboardMouse {
public:
  void setKey(platform::KeyCode key, bool down);
  void setMouseButton(platform::MouseButton button, bool down);

  // True for a move of the player's: a report of where the pointer already was (a window that gains
  // the focus sends one) is not.
  [[nodiscard]] bool movePointer(const platform::MouseMoved& moved);

  // Places the pointer without counting it as a move of the player's.
  void notePointer(const platform::MouseMoved& moved);

  void releaseAll();
  void endTick();

  [[nodiscard]] float value(const KeyBinding& binding) const;
  [[nodiscard]] float value(const MouseBinding& binding) const;

  // Where the pointer was last reported; nothing until the platform reported it.
  [[nodiscard]] const std::optional<platform::MouseMoved>& pointer() const { return pointer_; }

  // True during the tick in which the player moved the pointer.
  [[nodiscard]] bool pointerMoved() const { return pointerMoved_; }

private:
  std::unordered_set<platform::KeyCode> keysDown_;
  std::array<bool, platform::MouseButtonCount> mouseButtons_{};
  std::optional<platform::MouseMoved> pointer_;
  bool pointerMoved_ = false;
};

} // namespace dwe::input::keyboard_mouse
