#include <dwe/input/input_state.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

#include "event_visitor.hpp"
#include "overloaded.hpp"

namespace dwe::input {

using namespace platform;

InputState::InputState(ActionMap map, float deadzone) : map_{std::move(map)}, gamepads_{deadzone} {}

void InputState::handle(const Event& event) {
  std::visit(EventVisitor{*this}, event);
}

void InputState::notePointer(const MouseMoved& moved) {
  keyboardMouse_.notePointer(moved);
}

void InputState::endTick() {
  pressedThisTick_.clear();
  clickedThisTick_.clear();
  keyOrPadThisTick_.clear();
  keyboardMouse_.endTick();
  gamepads_.endTick();
}

float InputState::value(std::string_view action) const {
  float strongest = 0.0F;
  for (const Binding& binding : map_.bindings(action)) {
    strongest = std::max(strongest, bindingValue(binding));
  }
  return strongest;
}

bool InputState::isDown(std::string_view action) const {
  return value(action) >= gamepad::DownThreshold;
}

bool InputState::wasPressed(std::string_view action) const {
  return pressedThisTick_.contains(std::string{action});
}

bool InputState::wasClicked(std::string_view action) const {
  return clickedThisTick_.contains(std::string{action});
}

bool InputState::wasPressedByKeyOrPad(std::string_view action) const {
  return keyOrPadThisTick_.contains(std::string{action});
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

float InputState::bindingValue(const Binding& binding) const {
  return std::visit(
      Overloaded{
          [this](const KeyBinding& key) { return keyboardMouse_.value(key); },
          [this](const MouseBinding& mouse) { return keyboardMouse_.value(mouse); },
          [this](const GamepadButtonBinding& button) { return gamepads_.value(button); },
          [this](const GamepadAxisBinding& axis) { return gamepads_.value(axis); },
      },
      binding);
}

void InputState::notePressed(const Binding& changed, bool byMouse) {
  for (const ActionMap::Entry& entry : map_.entries()) {
    if (std::ranges::contains(entry.bindings, changed)) {
      pressedThisTick_.insert(entry.action);
      (byMouse ? clickedThisTick_ : keyOrPadThisTick_).insert(entry.action);
    }
  }
}

void InputState::useKeyboardMouse() {
  if (!touchScreen_) {
    lastDevice_ = DeviceKind::KeyboardMouse;
  }
}

void InputState::useGamepad(GamepadId id) {
  lastDevice_ = DeviceKind::Gamepad;
  gamepads_.use(id);
}

} // namespace dwe::input
