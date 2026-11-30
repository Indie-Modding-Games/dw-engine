#pragma once

#include <dwe/input/action_map.hpp>
#include <dwe/input/connected_gamepad.hpp>
#include <dwe/input/device_kind.hpp>
#include <dwe/input/gamepad/gamepads.hpp>
#include <dwe/input/gamepad/thresholds.hpp>
#include <dwe/input/keyboard_mouse/keyboard_mouse.hpp>
#include <dwe/input/vector2.hpp>
#include <dwe/platform/events.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace dwe::input {

// What the player is doing, in actions. It is fed with the platform's events and read by the game
// once per logic tick. Every connected gamepad drives the same actions.
class InputState {
public:
  // deadzone is the part of each stick half, from the center, that is ignored.
  explicit InputState(ActionMap map, float deadzone = gamepad::DefaultDeadzone);

  void handle(const platform::Event& event);

  // Closes a logic tick: what was pressed or released during it stops being reported.
  void endTick();

  // How strongly an action is held, from 0 to 1. Buttons and keys are 0 or 1; sticks and triggers
  // are analog.
  [[nodiscard]] float value(std::string_view action) const;

  [[nodiscard]] bool isDown(std::string_view action) const;

  // True during the tick in which the action went down, even if it was released before the tick
  // ran.
  [[nodiscard]] bool wasPressed(std::string_view action) const;

  // True during the tick in which the action went down from a mouse button (a click).
  [[nodiscard]] bool wasClicked(std::string_view action) const;

  // True during the tick in which the action went down from a key or a gamepad's control, not a
  // mouse button: a confirm that means the cursor's entry, whatever the pointer is on.
  [[nodiscard]] bool wasPressedByKeyOrPad(std::string_view action) const;

  // Where the pointer is in the window, in pixels as MouseMoved gives them; nothing until the
  // platform reported it.
  [[nodiscard]] std::optional<Vector2> pointer() const;

  // True during the tick in which the player moved the pointer: a report of where it already was
  // (a window that gains the focus reports it) does not count.
  [[nodiscard]] bool pointerMoved() const { return keyboardMouse_.pointerMoved(); }

  // Keeps where the pointer is from a move the input does not handle (one the UI keeps for
  // itself), so a click that follows lands where the pointer is. It is not a move of the player's.
  void notePointer(const platform::MouseMoved& moved);

  // A direction from four actions, with a length of at most 1.
  [[nodiscard]] Vector2 vector(std::string_view left, std::string_view right, std::string_view up,
                               std::string_view down) const;

  [[nodiscard]] DeviceKind lastDevice() const { return lastDevice_; }

  // On a touch screen the system's keys and pointer never switch the prompts to the keyboard.
  void setTouchScreen(bool on) { touchScreen_ = on; }

  // The family of the gamepad used last; meaningful when lastDevice() is Gamepad.
  [[nodiscard]] platform::GamepadFamily lastGamepadFamily() const { return gamepads_.lastFamily(); }

  [[nodiscard]] const std::vector<ConnectedGamepad>& gamepads() const {
    return gamepads_.connected();
  }

  // True during the tick in which a gamepad was disconnected, so the game can pause.
  [[nodiscard]] bool gamepadLost() const { return gamepads_.lost(); }

  [[nodiscard]] ActionMap& actionMap() { return map_; }
  [[nodiscard]] const ActionMap& actionMap() const { return map_; }

private:
  class EventVisitor;

  [[nodiscard]] float bindingValue(const Binding& binding) const;
  void notePressed(const Binding& changed, bool byMouse);
  void useGamepad(platform::GamepadId id);
  void useKeyboardMouse();

  ActionMap map_;
  keyboard_mouse::KeyboardMouse keyboardMouse_;
  gamepad::Gamepads gamepads_;

  std::unordered_set<std::string> pressedThisTick_;
  // The actions of pressedThisTick_ that a mouse button pressed, and those a key or a gamepad did.
  std::unordered_set<std::string> clickedThisTick_;
  std::unordered_set<std::string> keyOrPadThisTick_;
  DeviceKind lastDevice_ = DeviceKind::KeyboardMouse;
  bool touchScreen_ = false;
};

} // namespace dwe::input
