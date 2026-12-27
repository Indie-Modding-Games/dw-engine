#include "controls/ControlCapture.hpp"

#include <ControlName.hpp>
#include <InputKeys.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <variant>

namespace dwe::app {
namespace {

constexpr float RestedAxis = 0.35F;
constexpr float PushedAxis = 0.65F;

// The keys the system answers itself (the pad's guide button, the Windows and Command keys, which
// have no name) and Android's back.
bool offered(const input::Binding& control) {
  if (const auto* key = std::get_if<input::KeyBinding>(&control)) {
    return key->key != input::keys::SystemBack && !input::keyName(key->key).empty();
  }
  const auto* button = std::get_if<input::GamepadButtonBinding>(&control);
  return button == nullptr || button->button != platform::GamepadButton::Guide;
}

} // namespace

void ControlCapture::start(std::string action, input::ControlSide side,
                           const input::InputState& input) {
  action_ = std::move(action);
  side_ = side;
  left_ = WaitSeconds;
  last_.reset();
  for (std::size_t axis = 0; axis < rested_.size(); ++axis) {
    const auto held = [&](float direction) {
      return input.devices().pads().value(input::GamepadAxisBinding{
                 .axis = static_cast<platform::GamepadAxis>(axis), .direction = direction}) > 0.0F;
    };
    rested_[axis] = !held(1.0F) && !held(-1.0F);
  }
}

int ControlCapture::secondsLeft() const {
  return static_cast<int>(std::ceil(left_));
}

bool ControlCapture::advance(double nowSeconds) {
  left_ -= std::min(nowSeconds - last_.value_or(nowSeconds), LongestFrame);
  last_ = nowSeconds;
  return left_ > 0.0;
}

ControlCapture::Step ControlCapture::pressed(const input::Binding& control) const {
  if (input::sideOf(control) != side_) {
    return {.taken = true, .cancelled = side_ == input::ControlSide::KeyboardMouse};
  }
  return {.taken = true, .control = offered(control) ? std::optional{control} : std::nullopt};
}

ControlCapture::Step ControlCapture::takeAxis(const platform::GamepadAxisMoved& moved) {
  bool& rested = rested_[static_cast<std::size_t>(moved.axis)];
  if (std::abs(moved.value) <= RestedAxis) {
    rested = true;
    return {};
  }
  if (!rested || std::abs(moved.value) < PushedAxis) {
    return {.taken = true};
  }
  rested = false;
  return pressed(input::GamepadAxisBinding{.axis = moved.axis,
                                           .direction = moved.value > 0.0F ? 1.0F : -1.0F});
}

ControlCapture::Step ControlCapture::take(const platform::Event& event) {
  if (const auto* key = std::get_if<platform::KeyChanged>(&event); key != nullptr && key->down) {
    if (key->repeat) {
      return {.taken = true};
    }
    if (key->key == input::keys::Escape || key->key == input::keys::SystemBack) {
      return {.taken = true, .cancelled = true};
    }
    return pressed(input::KeyBinding{key->key});
  }
  if (const auto* mouse = std::get_if<platform::MouseButtonChanged>(&event);
      mouse != nullptr && mouse->down) {
    if (mouse->button == platform::MouseButton::Left ||
        mouse->button == platform::MouseButton::Right) {
      return {.taken = true, .cancelled = true};
    }
    return pressed(input::MouseBinding{mouse->button});
  }
  if (const auto* button = std::get_if<platform::GamepadButtonChanged>(&event);
      button != nullptr && button->down) {
    return pressed(input::GamepadButtonBinding{button->button});
  }
  if (const auto* axis = std::get_if<platform::GamepadAxisMoved>(&event)) {
    return takeAxis(*axis);
  }
  return {.taken = std::holds_alternative<platform::TextTyped>(event)};
}

} // namespace dwe::app
