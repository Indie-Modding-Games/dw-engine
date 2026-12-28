#pragma once

#include <ActionMap.hpp>
#include <ControlMaps.hpp>
#include <GamepadThresholds.hpp>
#include <InputDevices.hpp>
#include <InputVector2.hpp>
#include <KeyboardMouse.hpp>
#include <PlatformEvents.hpp>

#include <optional>
#include <string_view>

#include "state/TickPresses.hpp"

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

  // Which device the player used last and the connected gamepads.
  [[nodiscard]] const InputDevices& devices() const { return devices_; }

  // On a touch screen the system's keys and pointer never switch the prompts to the keyboard.
  void setTouchScreen(bool on) { devices_.setTouchScreen(on); }

  [[nodiscard]] ControlMaps& controls() { return controls_; }
  [[nodiscard]] const ControlMaps& controls() const { return controls_; }

private:
  friend class InputEventVisitor;

  ControlMaps controls_;
  keyboard_mouse::KeyboardMouse keyboardMouse_;
  InputDevices devices_;
  TickPresses presses_;
};

} // namespace dwe::input
