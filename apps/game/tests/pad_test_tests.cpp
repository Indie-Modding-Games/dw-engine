// The launcher's controller test (pad_test.hpp): it follows the platform's gamepad events.

#include <doctest/doctest.h>

#include <ostream>
#include <string>

#include "pad_test.hpp"

namespace dwe::app {

namespace {
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::GamepadFamily;

platform::Event connect(platform::GamepadId id, GamepadFamily family = GamepadFamily::Xbox) {
  return platform::GamepadConnected{.id = id, .family = family, .name = "Test pad"};
}
} // namespace

TEST_CASE("the controller test lights the buttons that are down") {
  PadTest pad;
  CHECK_FALSE(pad.connected());
  CHECK(pad.apply(connect(7)));
  CHECK(pad.connected());
  CHECK(pad.name() == "Test pad");
  CHECK_FALSE(pad.last().has_value());

  CHECK(pad.apply(
      platform::GamepadButtonChanged{.id = 7, .button = GamepadButton::South, .down = true}));
  CHECK(pad.down(GamepadButton::South));
  CHECK(pad.last() == std::optional<GamepadButton>{GamepadButton::South});
  CHECK(pad.presses() == 1);
  CHECK(pad.apply(
      platform::GamepadButtonChanged{.id = 7, .button = GamepadButton::South, .down = false}));
  CHECK_FALSE(pad.down(GamepadButton::South));
  // The last button pressed stays after it is let go.
  CHECK(pad.last() == std::optional<GamepadButton>{GamepadButton::South});
}

TEST_CASE("the controller test ignores events before a pad is connected and from another pad") {
  PadTest pad;
  CHECK_FALSE(pad.apply(
      platform::GamepadButtonChanged{.id = 7, .button = GamepadButton::East, .down = true}));
  CHECK_FALSE(pad.down(GamepadButton::East));
  pad.apply(connect(7));
  CHECK_FALSE(pad.apply(
      platform::GamepadButtonChanged{.id = 8, .button = GamepadButton::East, .down = true}));
  CHECK_FALSE(pad.down(GamepadButton::East));
  CHECK_FALSE(
      pad.apply(platform::GamepadAxisMoved{.id = 8, .axis = GamepadAxis::LeftX, .value = 1.0F}));
  CHECK_FALSE(pad.apply(platform::QuitRequested{}));
}

TEST_CASE("the controller test shows the sticks and triggers, with a small dead zone") {
  PadTest pad;
  pad.apply(connect(1));
  CHECK(pad.apply(platform::GamepadAxisMoved{.id = 1, .axis = GamepadAxis::LeftX, .value = -0.5F}));
  CHECK(pad.axis(GamepadAxis::LeftX) == doctest::Approx(-0.5F));
  CHECK(pad.apply(
      platform::GamepadAxisMoved{.id = 1, .axis = GamepadAxis::RightTrigger, .value = 1.0F}));
  CHECK(pad.axis(GamepadAxis::RightTrigger) == doctest::Approx(1.0F));
  // A stick that rests a hair off centre reads as centred, and that is no change.
  pad.apply(platform::GamepadAxisMoved{.id = 1, .axis = GamepadAxis::LeftY, .value = 0.0F});
  CHECK_FALSE(
      pad.apply(platform::GamepadAxisMoved{.id = 1, .axis = GamepadAxis::LeftY, .value = 0.01F}));
  CHECK(pad.axis(GamepadAxis::LeftY) == doctest::Approx(0.0F));
}

TEST_CASE("a disconnected pad lets go of everything") {
  PadTest pad;
  pad.apply(connect(3));
  pad.apply(platform::GamepadButtonChanged{.id = 3, .button = GamepadButton::Start, .down = true});
  pad.apply(platform::GamepadAxisMoved{.id = 3, .axis = GamepadAxis::LeftX, .value = 1.0F});
  CHECK(pad.apply(platform::GamepadDisconnected{.id = 3}));
  CHECK_FALSE(pad.connected());
  CHECK_FALSE(pad.down(GamepadButton::Start));
  CHECK(pad.axis(GamepadAxis::LeftX) == doctest::Approx(0.0F));
}

TEST_CASE("buttons are named as the pad's family prints them") {
  CHECK(padButtonLabel(GamepadButton::South, GamepadFamily::Xbox) == "A");
  CHECK(padButtonLabel(GamepadButton::South, GamepadFamily::PlayStation) == "Cross");
  CHECK(padButtonLabel(GamepadButton::West, GamepadFamily::PlayStation) == "Square");
  CHECK(padButtonLabel(GamepadButton::North, GamepadFamily::Nintendo) == "X");
  CHECK(padButtonLabel(GamepadButton::LeftShoulder, GamepadFamily::Generic) == "LB");
  // Every button has a name.
  for (std::size_t i = 0; i < platform::GamepadButtonCount; ++i) {
    CHECK(padButtonLabel(static_cast<GamepadButton>(i), GamepadFamily::Generic) != "?");
  }
}

} // namespace dwe::app
