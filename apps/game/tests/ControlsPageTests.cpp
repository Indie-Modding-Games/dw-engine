#include <ControlName.hpp>
#include <InputActionIds.hpp>
#include <InputKeys.hpp>

#include <doctest/doctest.h>

#include <string>

#include "controls/ControlCapture.hpp"

using namespace dwe;
using namespace dwe::app;
using namespace dwe::platform;
using input::ControlSide;
namespace keys = dwe::input::keys;

namespace {

constexpr GamepadId CapturePad = 7;

input::InputState withPad() {
  input::InputState state{input::defaultActionMap()};
  state.handle(GamepadConnected{.id = CapturePad, .family = GamepadFamily::Xbox, .name = "pad"});
  return state;
}

ControlCapture waitingFor(ControlSide side) {
  ControlCapture capture;
  capture.start(std::string{input::actions::Care}, side, withPad());
  return capture;
}

KeyChanged pressed(KeyCode key) {
  return {.key = key, .down = true, .repeat = false};
}

} // namespace

TEST_CASE("the wait for a key takes the first one pressed") {
  ControlCapture capture = waitingFor(ControlSide::KeyboardMouse);
  // The key that opened the wait is let go first.
  CHECK_FALSE(capture.take(KeyChanged{.key = keys::Space, .down = false, .repeat = false}).taken);
  const ControlCapture::Step key = capture.take(pressed(keys::H));
  CHECK(key.taken);
  REQUIRE(key.control.has_value());
  CHECK(input::controlName(*key.control) == "key:h");

  const ControlCapture::Step wheel =
      capture.take(MouseButtonChanged{.button = MouseButton::Middle, .down = true});
  REQUIRE(wheel.control.has_value());
  CHECK(input::controlName(*wheel.control) == "mouse:middle");
}

TEST_CASE("escape and the pointer's buttons cancel the wait on either side") {
  for (const ControlSide side : {ControlSide::KeyboardMouse, ControlSide::Gamepad}) {
    CHECK(waitingFor(side).take(pressed(keys::Escape)).cancelled);
    CHECK(waitingFor(side)
              .take(MouseButtonChanged{.button = MouseButton::Left, .down = true})
              .cancelled);
  }
  // A pad in hand is no answer to a wait for a key.
  CHECK(
      waitingFor(ControlSide::KeyboardMouse)
          .take(GamepadButtonChanged{.id = CapturePad, .button = GamepadButton::East, .down = true})
          .cancelled);
}

TEST_CASE("the wait for a gamepad's button ignores the keys") {
  ControlCapture capture = waitingFor(ControlSide::Gamepad);
  const ControlCapture::Step key = capture.take(pressed(keys::H));
  CHECK(key.taken);
  CHECK_FALSE(key.cancelled);
  CHECK_FALSE(key.control.has_value());

  CHECK_FALSE(capture
                  .take(GamepadButtonChanged{
                      .id = CapturePad, .button = GamepadButton::Guide, .down = true})
                  .control.has_value());
  const ControlCapture::Step button = capture.take(
      GamepadButtonChanged{.id = CapturePad, .button = GamepadButton::North, .down = true});
  REQUIRE(button.control.has_value());
  CHECK(input::controlName(*button.control) == "gamepad:north");
}

TEST_CASE("a stick answers only after it was let go") {
  input::InputState state = withPad();
  state.handle(GamepadAxisMoved{.id = CapturePad, .axis = GamepadAxis::LeftY, .value = 1.0F});
  ControlCapture capture;
  capture.start(std::string{input::actions::MoveUp}, ControlSide::Gamepad, state);
  const auto stick = [&capture](float value) {
    return capture.take(
        GamepadAxisMoved{.id = CapturePad, .axis = GamepadAxis::LeftY, .value = value});
  };
  CHECK_FALSE(stick(0.9F).control.has_value());
  CHECK_FALSE(stick(0.0F).control.has_value());
  CHECK_FALSE(stick(-0.5F).control.has_value());
  const ControlCapture::Step up = stick(-0.8F);
  REQUIRE(up.control.has_value());
  CHECK(input::controlName(*up.control) == "gamepad:left_stick_up");
}

TEST_CASE("the wait runs out by itself") {
  ControlCapture capture = waitingFor(ControlSide::KeyboardMouse);
  CHECK(capture.secondsLeft() == 8);
  double now = 100.0;
  CHECK(capture.advance(now));
  const auto wait = [&](double seconds) {
    bool waits = true;
    for (int frame = 0; frame < static_cast<int>(seconds * 10.0); ++frame) {
      now += 0.1;
      waits = capture.advance(now);
    }
    return waits;
  };
  CHECK(wait(5.5));
  CHECK(capture.secondsLeft() == 3);
  now += 60.0; // the computer stopped for a minute
  CHECK(capture.advance(now));
  CHECK(capture.secondsLeft() == 3);
  CHECK_FALSE(wait(2.5));
}
