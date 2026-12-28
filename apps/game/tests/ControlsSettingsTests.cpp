// The player's controls in the settings file (docs/architecture/controls.md, «Changing the
// controls»).

#include <ControlRebinding.hpp>
#include <InputActionIds.hpp>

#include <doctest/doctest.h>

#include <string>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {
namespace {

using input::ControlRebinding;
using input::ControlSide;

constexpr input::KeyBinding KeyK{14};
constexpr input::GamepadButtonBinding North{platform::GamepadButton::North};

TEST_CASE("a settings file from before the controls page keeps today's controls") {
  const auto old = parseUserSettings("hd_scenery: false\n");
  REQUIRE(old.has_value());
  CHECK_FALSE(old->app.keyboardControls.has_value());
  CHECK_FALSE(old->app.gamepadControls.has_value());
}

TEST_CASE("the player's controls survive a write and a read of the settings") {
  ControlRebinding mine;
  REQUIRE(mine.rebind("care", KeyK).kind == input::RebindOutcome::Kind::Bound);
  REQUIRE(mine.rebind("confirm", North, true).kind == input::RebindOutcome::Kind::Bound);

  UserSettings settings;
  settings.app.keyboardControls = mine.changes(ControlSide::KeyboardMouse);
  settings.app.gamepadControls = mine.changes(ControlSide::Gamepad);
  const auto text = formatUserSettings(settings);
  REQUIRE(text.has_value());
  const auto read = parseUserSettings(*text);
  REQUIRE(read.has_value());

  ControlRebinding again;
  again.apply(ControlSide::KeyboardMouse, read->app.keyboardControls.value_or(std::string{}));
  again.apply(ControlSide::Gamepad, read->app.gamepadControls.value_or(std::string{}));
  CHECK(again.anyChanged());
  CHECK(again.changes(ControlSide::KeyboardMouse) == mine.changes(ControlSide::KeyboardMouse));
  CHECK(again.changes(ControlSide::Gamepad) == mine.changes(ControlSide::Gamepad));
}

} // namespace
} // namespace dwe::app
