#pragma once

#include <AxisBinding.hpp>
#include <AxisMove.hpp>
#include <ButtonBinding.hpp>
#include <ConnectedGamepad.hpp>
#include <PadState.hpp>
#include <PlatformEvents.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::input::gamepad {

enum class PadSet : std::uint8_t { All, Pads, Touch };

// The connected gamepads and what each one holds. Every pad drives the same bindings.
class Gamepads {
public:
  // deadzone is the part of each stick half, from the center, that is ignored.
  explicit Gamepads(float deadzone);

  void connect(const platform::GamepadConnected& connected);
  void disconnect(platform::GamepadId id);

  // False for a pad that is not connected: the event is ignored.
  [[nodiscard]] bool setButton(const platform::GamepadButtonChanged& changed);
  [[nodiscard]] std::optional<AxisMove> moveAxis(const platform::GamepadAxisMoved& moved);

  // The player used this pad: its family becomes lastFamily().
  void use(platform::GamepadId id);

  void releaseAll();
  void endTick();

  [[nodiscard]] float value(const ButtonBinding& binding, PadSet pads = PadSet::All) const;
  [[nodiscard]] float value(const AxisBinding& binding, PadSet pads = PadSet::All) const;

  [[nodiscard]] platform::GamepadFamily lastFamily() const { return lastFamily_; }
  [[nodiscard]] const std::vector<ConnectedGamepad>& connected() const { return connected_; }

  // True during the tick in which a gamepad was disconnected.
  [[nodiscard]] bool lost() const { return lost_; }

private:
  [[nodiscard]] PadState* find(platform::GamepadId id);
  [[nodiscard]] float axisHalf(float raw, float direction) const;

  float deadzone_;
  std::vector<PadState> states_;
  std::vector<ConnectedGamepad> connected_;
  platform::GamepadFamily lastFamily_ = platform::GamepadFamily::Generic;
  bool lost_ = false;
};

} // namespace dwe::input::gamepad
