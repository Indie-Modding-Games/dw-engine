#include <InputKeys.hpp>
#include <InputState.hpp>

#include <doctest/doctest.h>

using namespace dwe::input;
using namespace dwe::platform;

namespace {

constexpr GamepadId Pad = 7;

InputState withGamepad() {
  InputState input{defaultActionMap()};
  input.handle(
      GamepadConnected{.id = Pad, .family = GamepadFamily::PlayStation, .name = "DualSense"});
  return input;
}

} // namespace

TEST_CASE("a key drives every action bound to it") {
  InputState input{defaultActionMap()};
  input.handle(KeyChanged{.key = keys::Return, .down = true, .repeat = false});
  CHECK(input.isDown("confirm"));
  CHECK(input.wasPressed("confirm"));
  CHECK_FALSE(input.isDown("cancel"));
  CHECK(input.devices().lastDevice() == DeviceKind::KeyboardMouse);
}

TEST_CASE("a press is reported for one tick, even if released before the tick") {
  InputState input{defaultActionMap()};
  input.handle(KeyChanged{.key = keys::Space, .down = true, .repeat = false});
  input.handle(KeyChanged{.key = keys::Space, .down = false, .repeat = false});
  CHECK_FALSE(input.isDown("confirm"));
  CHECK(input.wasPressed("confirm"));
  input.endTick();
  CHECK_FALSE(input.wasPressed("confirm"));
}

TEST_CASE("key repeats are not new presses") {
  InputState input{defaultActionMap()};
  input.handle(KeyChanged{.key = keys::Return, .down = true, .repeat = false});
  input.endTick();
  input.handle(KeyChanged{.key = keys::Return, .down = true, .repeat = true});
  CHECK_FALSE(input.wasPressed("confirm"));
  CHECK(input.isDown("confirm"));
}

TEST_CASE("gamepad buttons drive actions and switch the prompts to that gamepad") {
  InputState input = withGamepad();
  input.handle(GamepadButtonChanged{.id = Pad, .button = GamepadButton::East, .down = true});
  CHECK(input.isDown("cancel"));
  CHECK(input.devices().lastDevice() == DeviceKind::Gamepad);
  CHECK(input.devices().lastGamepadFamily() == GamepadFamily::PlayStation);
}

TEST_CASE("only a real pointer move switches back to the keyboard and mouse") {
  InputState input = withGamepad();
  input.handle(MouseMoved{.x = 100.0F, .y = 50.0F});
  input.handle(GamepadButtonChanged{.id = Pad, .button = GamepadButton::South, .down = true});
  // The window reports the pointer where it was, as when it gains the focus.
  input.handle(MouseMoved{.x = 100.0F, .y = 50.0F});
  CHECK(input.devices().lastDevice() == DeviceKind::Gamepad);
  input.handle(MouseMoved{.x = 140.0F, .y = 50.0F});
  CHECK(input.devices().lastDevice() == DeviceKind::KeyboardMouse);
}

TEST_CASE("a diagonal direction never exceeds length 1") {
  InputState input{defaultActionMap()};
  input.handle(KeyChanged{.key = keys::D, .down = true, .repeat = false});
  input.handle(KeyChanged{.key = keys::S, .down = true, .repeat = false});
  const Vector2 move = input.vector("move_left", "move_right", "move_up", "move_down");
  CHECK(move.x == doctest::Approx(0.7071F).epsilon(0.001));
  CHECK(move.y == doctest::Approx(0.7071F).epsilon(0.001));
}

TEST_CASE("an action can be rebound") {
  InputState input{defaultActionMap()};
  ActionMap map = input.controls().player();
  map.clear("confirm");
  map.bind("confirm", KeyBinding{keys::E});
  map.bind("confirm", GamepadButtonBinding{GamepadButton::North});
  input.controls().setPlayer(map);
  CHECK(input.controls().revision() == 1);
  input.handle(KeyChanged{.key = keys::Return, .down = true, .repeat = false});
  CHECK_FALSE(input.isDown("confirm"));
  input.handle(KeyChanged{.key = keys::E, .down = true, .repeat = false});
  CHECK(input.isDown("confirm"));
}

TEST_CASE("the touch screen's buttons keep the default controls") {
  InputState input = withGamepad();
  constexpr GamepadId Touch = 9;
  input.handle(GamepadConnected{.id = Touch, .family = GamepadFamily::Touch, .name = "touch"});
  ActionMap map = input.controls().player();
  map.clear("confirm");
  map.bind("confirm", GamepadButtonBinding{GamepadButton::North});
  input.controls().setPlayer(map);

  input.handle(GamepadButtonChanged{.id = Touch, .button = GamepadButton::South, .down = true});
  CHECK(input.isDown("confirm"));
  CHECK(input.wasPressed("confirm"));
  input.handle(GamepadButtonChanged{.id = Touch, .button = GamepadButton::South, .down = false});
  input.endTick();

  input.handle(GamepadButtonChanged{.id = Pad, .button = GamepadButton::South, .down = true});
  CHECK_FALSE(input.isDown("confirm"));
  CHECK_FALSE(input.wasPressed("confirm"));
  input.handle(GamepadButtonChanged{.id = Pad, .button = GamepadButton::North, .down = true});
  CHECK(input.isDown("confirm"));
}

TEST_CASE("losing focus releases everything that was held") {
  InputState input = withGamepad();
  input.handle(KeyChanged{.key = keys::Return, .down = true, .repeat = false});
  input.handle(GamepadAxisMoved{.id = Pad, .axis = GamepadAxis::LeftX, .value = 1.0F});
  CHECK(input.isDown("confirm"));
  CHECK(input.isDown("move_right"));
  input.handle(FocusLost{});
  CHECK_FALSE(input.isDown("confirm"));
  CHECK_FALSE(input.isDown("move_right"));
  CHECK(input.value("move_right") == doctest::Approx(0.0F));
}

TEST_CASE("walk is held with either shift key or the gamepad's right shoulder") {
  InputState input = withGamepad();
  CHECK_FALSE(input.isDown("walk"));
  input.handle(KeyChanged{.key = keys::LeftShift, .down = true, .repeat = false});
  CHECK(input.isDown("walk"));
  input.handle(KeyChanged{.key = keys::LeftShift, .down = false, .repeat = false});
  input.handle(KeyChanged{.key = keys::RightShift, .down = true, .repeat = false});
  CHECK(input.isDown("walk"));
  input.handle(KeyChanged{.key = keys::RightShift, .down = false, .repeat = false});
  input.handle(
      GamepadButtonChanged{.id = Pad, .button = GamepadButton::RightShoulder, .down = true});
  CHECK(input.isDown("walk"));
  CHECK(input.devices().lastDevice() == DeviceKind::Gamepad);
}

TEST_CASE("a click tells itself apart from a key's or a gamepad's press of the same action") {
  InputState input = withGamepad();
  input.handle(MouseButtonChanged{.button = MouseButton::Left, .down = true});
  CHECK(input.wasPressed("confirm"));
  CHECK(input.wasClicked("confirm"));
  CHECK_FALSE(input.wasPressedByKeyOrPad("confirm"));
  input.endTick();
  CHECK_FALSE(input.wasClicked("confirm"));
  input.handle(KeyChanged{.key = keys::Return, .down = true, .repeat = false});
  CHECK(input.wasPressedByKeyOrPad("confirm"));
  CHECK_FALSE(input.wasClicked("confirm"));
  input.endTick();
  input.handle(GamepadButtonChanged{.id = Pad, .button = GamepadButton::South, .down = true});
  CHECK(input.wasPressedByKeyOrPad("confirm"));
  CHECK_FALSE(input.wasClicked("confirm"));
}

TEST_CASE("the touch controls are the device in use as soon as they connect") {
  InputState input{defaultActionMap()};
  input.handle(GamepadConnected{.id = Pad, .family = GamepadFamily::Touch, .name = "Touch"});
  CHECK(input.devices().lastDevice() == DeviceKind::Gamepad);
  CHECK(input.devices().lastGamepadFamily() == GamepadFamily::Touch);
}
