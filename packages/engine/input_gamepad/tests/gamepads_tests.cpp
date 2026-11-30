#include <dwe/input/gamepad/gamepads.hpp>
#include <dwe/input/gamepad/thresholds.hpp>

#include <doctest/doctest.h>

using namespace dwe::input::gamepad;
using namespace dwe::platform;

namespace {

constexpr GamepadId Pad = 7;
constexpr ButtonBinding South{GamepadButton::South};
constexpr AxisBinding Right{.axis = GamepadAxis::LeftX, .direction = 1.0F};
constexpr AxisBinding Left{.axis = GamepadAxis::LeftX, .direction = -1.0F};

Gamepads withGamepad() {
  Gamepads pads{DefaultDeadzone};
  pads.connect(GamepadConnected{.id = Pad, .family = GamepadFamily::Xbox, .name = "Pad"});
  return pads;
}

} // namespace

TEST_CASE("events of an unknown gamepad are ignored") {
  Gamepads pads{DefaultDeadzone};
  CHECK_FALSE(pads.setButton(
      GamepadButtonChanged{.id = Pad, .button = GamepadButton::South, .down = true}));
  CHECK(pads.value(South) == 0.0F);
}

TEST_CASE("the stick deadzone is ignored and the rest is rescaled") {
  Gamepads pads = withGamepad();
  CHECK(pads.moveAxis(GamepadAxisMoved{.id = Pad, .axis = GamepadAxis::LeftX, .value = 0.1F}));
  CHECK(pads.value(Right) == doctest::Approx(0.0F));
  CHECK(pads.moveAxis(GamepadAxisMoved{.id = Pad, .axis = GamepadAxis::LeftX, .value = 0.6F}));
  CHECK(pads.value(Right) == doctest::Approx(0.5F));
  CHECK(pads.value(Left) == doctest::Approx(0.0F));
}

TEST_CASE("pushing a stick past the middle is a press") {
  Gamepads pads = withGamepad();
  const auto move =
      pads.moveAxis(GamepadAxisMoved{.id = Pad, .axis = GamepadAxis::LeftY, .value = -0.9F});
  REQUIRE(move);
  CHECK(move->active);
  CHECK(move->pressed == AxisBinding{.axis = GamepadAxis::LeftY, .direction = -1.0F});
}

TEST_CASE("a stick is pressed exactly when it starts to count as down") {
  Gamepads pads = withGamepad();
  // 0.55 is past the middle of the raw range but, after the deadzone, still short of it.
  const auto shy =
      pads.moveAxis(GamepadAxisMoved{.id = Pad, .axis = GamepadAxis::LeftX, .value = 0.55F});
  REQUIRE(shy);
  CHECK(pads.value(Right) < DownThreshold);
  CHECK_FALSE(shy->pressed);
  const auto past =
      pads.moveAxis(GamepadAxisMoved{.id = Pad, .axis = GamepadAxis::LeftX, .value = 0.7F});
  REQUIRE(past);
  CHECK(pads.value(Right) >= DownThreshold);
  CHECK(past->pressed == Right);
}

TEST_CASE("disconnecting a gamepad is reported for one tick and releases its controls") {
  Gamepads pads = withGamepad();
  CHECK(pads.setButton(
      GamepadButtonChanged{.id = Pad, .button = GamepadButton::South, .down = true}));
  pads.disconnect(Pad);
  CHECK(pads.lost());
  CHECK(pads.value(South) == 0.0F);
  CHECK(pads.connected().empty());
  pads.endTick();
  CHECK_FALSE(pads.lost());
}

TEST_CASE("the family of the pad used last is kept") {
  Gamepads pads = withGamepad();
  pads.use(Pad);
  CHECK(pads.lastFamily() == GamepadFamily::Xbox);
}
