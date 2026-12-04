#pragma once

#include <dwe/core/math.hpp>
#include <dwe/platform/events.hpp>

#include <string_view>
#include <vector>

#include "autotest/ActionQueue.hpp"
#include "autotest/AutotestRoute.hpp"
#include "autotest/VirtualGamepad.hpp"

namespace dwe::app {

// How long the driver holds a tapped control, and waits after it, in logic ticks.
inline constexpr int TapTicks = 3;

// The driver's hands on the keyboard, the mouse and the virtual gamepad: each press, move or click
// is queued and runs when its ticks come.
class Controls {
public:
  explicit Controls(platform::GamepadFamily family) : gamepad_(family) {}

  [[nodiscard]] ActionQueue& queue() { return queue_; }
  [[nodiscard]] VirtualGamepad& gamepad() { return gamepad_; }

  void key(platform::KeyCode code, bool down, int afterTicks = 0);
  void button(platform::GamepadButton pressed, bool down, int afterTicks = 0);
  void axis(platform::GamepadAxis moved, float value);
  // Presses and releases an action's control on a device: menu, pause, confirm, cancel, the four
  // directions and the tabs.
  void tap(AutotestDevice device, std::string_view action);
  void clickAt(glm::vec2 window, platform::MouseButton pressed = platform::MouseButton::Left);
  // Holds the left button down at a window point for a number of logic ticks: the player walks
  // towards it.
  void holdAt(glm::vec2 window, int ticks);
  // Moves the pointer there with no button.
  void hover(glm::vec2 window);
  // Walks along the stick's direction: the stick on a gamepad, the eight key directions otherwise.
  void steer(AutotestDevice device, glm::vec2 stick, bool walk);
  void releaseMovement();

private:
  ActionQueue queue_;
  VirtualGamepad gamepad_;
  // The keys held by the driver, to release them.
  std::vector<platform::KeyCode> keysDown_;
  // The gamepad's walk button is held.
  bool walkButtonDown_ = false;
  glm::vec2 stick_{0.0F};
};

} // namespace dwe::app
