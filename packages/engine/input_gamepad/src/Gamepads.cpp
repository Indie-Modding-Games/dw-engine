#include <GamepadThresholds.hpp>
#include <Gamepads.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace dwe::input::gamepad {

using namespace platform;

namespace {

constexpr std::array AxisDirections{1.0F, -1.0F};

bool reads(PadSet pads, const PadState& state) {
  return pads == PadSet::All || state.touch == (pads == PadSet::Touch);
}

} // namespace

Gamepads::Gamepads(float deadzone) : deadzone_{deadzone} {}

void Gamepads::connect(const GamepadConnected& connected) {
  if (find(connected.id) != nullptr) {
    return;
  }
  states_.push_back(
      PadState{.id = connected.id, .touch = connected.family == GamepadFamily::Touch});
  connected_.push_back(
      ConnectedGamepad{.id = connected.id, .family = connected.family, .name = connected.name});
}

void Gamepads::disconnect(GamepadId id) {
  std::erase_if(states_, [id](const PadState& state) { return state.id == id; });
  std::erase_if(connected_, [id](const ConnectedGamepad& pad) { return pad.id == id; });
  lost_ = true;
}

bool Gamepads::setButton(const GamepadButtonChanged& changed) {
  PadState* state = find(changed.id);
  if (state == nullptr) {
    return false;
  }
  state->buttons[std::to_underlying(changed.button)] = changed.down;
  return true;
}

std::optional<AxisMove> Gamepads::moveAxis(const GamepadAxisMoved& moved) {
  PadState* state = find(moved.id);
  if (state == nullptr) {
    return std::nullopt;
  }
  float& axis = state->axes[std::to_underlying(moved.axis)];
  const float before = std::exchange(axis, moved.value);
  AxisMove move{.active = std::abs(moved.value) > deadzone_, .pressed = std::nullopt};
  for (const float direction : AxisDirections) {
    if (axisHalf(before, direction) < DownThreshold &&
        axisHalf(moved.value, direction) >= DownThreshold) {
      move.pressed = AxisBinding{.axis = moved.axis, .direction = direction};
    }
  }
  return move;
}

void Gamepads::use(GamepadId id) {
  const auto pad = std::ranges::find(connected_, id, &ConnectedGamepad::id);
  if (pad != connected_.end()) {
    lastFamily_ = pad->family;
  }
}

void Gamepads::releaseAll() {
  for (PadState& state : states_) {
    state.buttons.fill(false);
    state.axes.fill(0.0F);
  }
}

void Gamepads::endTick() {
  lost_ = false;
}

float Gamepads::value(const ButtonBinding& binding, PadSet pads) const {
  const bool held = std::ranges::any_of(states_, [&](const PadState& state) {
    return reads(pads, state) && state.buttons[std::to_underlying(binding.button)];
  });
  return held ? 1.0F : 0.0F;
}

float Gamepads::value(const AxisBinding& binding, PadSet pads) const {
  float strongest = 0.0F;
  for (const PadState& state : states_) {
    if (reads(pads, state)) {
      strongest = std::max(
          strongest, axisHalf(state.axes[std::to_underlying(binding.axis)], binding.direction));
    }
  }
  return strongest;
}

PadState* Gamepads::find(GamepadId id) {
  const auto found = std::ranges::find(states_, id, &PadState::id);
  return found == states_.end() ? nullptr : &*found;
}

float Gamepads::axisHalf(float raw, float direction) const {
  const float half = std::max(0.0F, raw * direction);
  return std::clamp((half - deadzone_) / (1.0F - deadzone_), 0.0F, 1.0F);
}

} // namespace dwe::input::gamepad
