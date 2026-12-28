#include <InputState.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

#include "event_visitor.hpp"
#include "overloaded.hpp"

namespace dwe::input {

using namespace platform;

namespace {

using gamepad::PadSet;

float bindingValue(const keyboard_mouse::KeyboardMouse& keyboardMouse,
                   const gamepad::Gamepads& gamepads, const Binding& binding, PadSet pads) {
  return std::visit(
      Overloaded{
          [&](const KeyBinding& key) { return keyboardMouse.value(key); },
          [&](const MouseBinding& mouse) { return keyboardMouse.value(mouse); },
          [&](const GamepadButtonBinding& button) { return gamepads.value(button, pads); },
          [&](const GamepadAxisBinding& axis) { return gamepads.value(axis, pads); },
      },
      binding);
}

bool isPadControl(const Binding& binding) {
  return std::holds_alternative<GamepadButtonBinding>(binding) ||
         std::holds_alternative<GamepadAxisBinding>(binding);
}

} // namespace

InputState::InputState(ActionMap map, float deadzone)
    : controls_{std::move(map)}, devices_{deadzone} {}

void InputState::handle(const Event& event) {
  std::visit(InputEventVisitor{*this}, event);
}

void InputState::notePointer(const MouseMoved& moved) {
  keyboardMouse_.notePointer(moved);
}

void InputState::endTick() {
  presses_.clear();
  keyboardMouse_.endTick();
  devices_.pads().endTick();
}

float InputState::value(std::string_view action) const {
  float strongest = 0.0F;
  for (const Binding& binding : controls_.player().bindings(action)) {
    strongest =
        std::max(strongest, bindingValue(keyboardMouse_, devices_.pads(), binding, PadSet::Pads));
  }
  for (const Binding& binding : controls_.touch().bindings(action)) {
    if (isPadControl(binding)) {
      strongest = std::max(strongest,
                           bindingValue(keyboardMouse_, devices_.pads(), binding, PadSet::Touch));
    }
  }
  return strongest;
}

bool InputState::isDown(std::string_view action) const {
  return value(action) >= gamepad::DownThreshold;
}

bool InputState::wasPressed(std::string_view action) const {
  return presses_.pressed(action);
}

bool InputState::wasClicked(std::string_view action) const {
  return presses_.clicked(action);
}

bool InputState::wasPressedByKeyOrPad(std::string_view action) const {
  return presses_.byKeyOrPad(action);
}

std::optional<Vector2> InputState::pointer() const {
  const std::optional<MouseMoved>& place = keyboardMouse_.pointer();
  if (!place) {
    return std::nullopt;
  }
  return Vector2{.x = place->x, .y = place->y};
}

Vector2 InputState::vector(std::string_view left, std::string_view right, std::string_view up,
                           std::string_view down) const {
  Vector2 direction{.x = value(right) - value(left), .y = value(down) - value(up)};
  const float length = std::hypot(direction.x, direction.y);
  if (length > 1.0F) {
    direction.x /= length;
    direction.y /= length;
  }
  return direction;
}

} // namespace dwe::input
