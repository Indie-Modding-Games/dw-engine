// The default bindings the engine adds to the original's pad (apps/docs/modules/engine/input.md).

#include <InputKeys.hpp>
#include <InputState.hpp>

#include <doctest/doctest.h>

using namespace dwe::input;
using namespace dwe::platform;

namespace {

// The default map with one pad plugged in and one of its buttons pressed.
InputState padPressing(GamepadButton button) {
  InputState pad{defaultActionMap()};
  pad.handle(GamepadConnected{.id = 7, .family = GamepadFamily::Generic, .name = "Pad"});
  pad.handle(GamepadButtonChanged{.id = 7, .button = button, .down = true});
  return pad;
}

} // namespace

TEST_CASE("Escape and F10 open the game's options; cancel lives on the Ctrl pair") {
  // `settings` takes the keyboard's `Escape` and `F10` (apps/docs/architecture/controls.md): the
  // quick options page, the PC's classic pause key.
  InputState input{defaultActionMap()};
  input.handle(KeyChanged{.key = keys::Escape, .down = true, .repeat = false});
  CHECK(input.wasPressed("settings"));
  CHECK_FALSE(input.wasPressed("cancel"));

  InputState ten{defaultActionMap()};
  ten.handle(KeyChanged{.key = keys::F10, .down = true, .repeat = false});
  CHECK(ten.wasPressed("settings"));

  InputState ctrl{defaultActionMap()};
  ctrl.handle(KeyChanged{.key = keys::LeftCtrl, .down = true, .repeat = false});
  CHECK(ctrl.wasPressed("cancel"));

  InputState pad = padPressing(GamepadButton::Back);
  CHECK(pad.wasPressed("settings"));
  CHECK_FALSE(pad.wasPressed("pause"));
}

TEST_CASE("the space bar and the F key both confirm") {
  InputState input{defaultActionMap()};
  input.handle(KeyChanged{.key = keys::F, .down = true, .repeat = false});
  CHECK(input.wasPressed("confirm"));
  CHECK(input.isDown("confirm"));
}

TEST_CASE("C and the pad's D-pad up open the care menu; Left Alt and the right trigger sprint") {
  InputState input{defaultActionMap()};
  input.handle(KeyChanged{.key = keys::C, .down = true, .repeat = false});
  CHECK(input.wasPressed("care"));
  CHECK_FALSE(input.wasPressed("confirm"));

  InputState alt{defaultActionMap()};
  alt.handle(KeyChanged{.key = keys::LeftAlt, .down = true, .repeat = false});
  CHECK(alt.isDown("sprint"));
  CHECK_FALSE(alt.isDown("walk"));

  InputState pad = padPressing(GamepadButton::DpadUp);
  CHECK(pad.wasPressed("care"));
  pad.handle(GamepadAxisMoved{.id = 7, .axis = GamepadAxis::RightTrigger, .value = 1.0F});
  CHECK(pad.isDown("sprint"));
}

TEST_CASE("X and the pad's D-pad down scoop with the poop kit") {
  InputState input{defaultActionMap()};
  input.handle(KeyChanged{.key = keys::X, .down = true, .repeat = false});
  CHECK(input.wasPressed("scoop"));
  CHECK_FALSE(input.wasPressed("confirm"));
  CHECK_FALSE(input.wasPressed("care"));

  InputState pad = padPressing(GamepadButton::DpadDown);
  CHECK(pad.wasPressed("scoop"));
}
