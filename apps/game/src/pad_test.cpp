#include "pad_test.hpp"

#include <algorithm>
#include <cmath>
#include <variant>

#include "launcher_screen.hpp"

namespace dwe::app {

namespace {
// A stick that rests a little off centre is not a movement.
constexpr float AxisNoise = 0.02F;
} // namespace

bool PadTest::apply(const platform::Event& event) {
  using namespace platform;
  if (const auto* connected = std::get_if<GamepadConnected>(&event)) {
    connected_ = true;
    id_ = connected->id;
    name_ = connected->name;
    family_ = connected->family;
    buttons_.fill(false);
    axes_.fill(0.0F);
    last_.reset();
    presses_ = 0;
    return true;
  }
  if (const auto* gone = std::get_if<GamepadDisconnected>(&event)) {
    if (!connected_ || gone->id != id_) {
      return false;
    }
    connected_ = false;
    buttons_.fill(false);
    axes_.fill(0.0F);
    return true;
  }
  if (const auto* button = std::get_if<GamepadButtonChanged>(&event)) {
    if (!connected_ || button->id != id_) {
      return false;
    }
    buttons_[static_cast<std::size_t>(button->button)] = button->down;
    if (button->down) {
      last_ = button->button;
      ++presses_;
    }
    return true;
  }
  if (const auto* moved = std::get_if<GamepadAxisMoved>(&event)) {
    if (!connected_ || moved->id != id_) {
      return false;
    }
    float& stored = axes_[static_cast<std::size_t>(moved->axis)];
    const float value =
        std::abs(moved->value) < AxisNoise ? 0.0F : std::clamp(moved->value, -1.0F, 1.0F);
    const bool changed = value != stored;
    stored = value;
    return changed;
  }
  return false;
}

std::string_view padButtonLabel(platform::GamepadButton button, platform::GamepadFamily family) {
  using platform::GamepadButton;
  switch (button) {
  case GamepadButton::South:
    return acceptButtonName(family);
  case GamepadButton::East:
    return backButtonName(family);
  case GamepadButton::West:
    return family == platform::GamepadFamily::PlayStation ? "Square"
           : family == platform::GamepadFamily::Nintendo   ? "Y"
                                                           : "X";
  case GamepadButton::North:
    return menuButtonName(family);
  case GamepadButton::Back:
    return "Select";
  case GamepadButton::Guide:
    return "Guide";
  case GamepadButton::Start:
    return "Start";
  case GamepadButton::LeftStick:
    return "L3";
  case GamepadButton::RightStick:
    return "R3";
  case GamepadButton::LeftShoulder:
    return "LB";
  case GamepadButton::RightShoulder:
    return "RB";
  case GamepadButton::DpadUp:
    return "Up";
  case GamepadButton::DpadDown:
    return "Down";
  case GamepadButton::DpadLeft:
    return "Left";
  case GamepadButton::DpadRight:
    return "Right";
  }
  return "?";
}

std::string_view padAxisLabel(platform::GamepadAxis axis) {
  using platform::GamepadAxis;
  switch (axis) {
  case GamepadAxis::LeftX:
    return "Left stick X";
  case GamepadAxis::LeftY:
    return "Left stick Y";
  case GamepadAxis::RightX:
    return "Right stick X";
  case GamepadAxis::RightY:
    return "Right stick Y";
  case GamepadAxis::LeftTrigger:
    return "Left trigger";
  case GamepadAxis::RightTrigger:
    return "Right trigger";
  }
  return "?";
}

} // namespace dwe::app
