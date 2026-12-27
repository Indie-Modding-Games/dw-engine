#include <ControlName.hpp>
#include <ControlRebinding.hpp>
#include <InputActionIds.hpp>
#include <InputKeys.hpp>
#include <RebindableActions.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

using namespace dwe::input;
using dwe::platform::GamepadAxis;
using dwe::platform::GamepadButton;
using dwe::platform::KeyCode;
using dwe::platform::MouseButton;
using Kind = RebindOutcome::Kind;

namespace {

constexpr KeyCode K = 14;
// Held next to another key, or read by the map viewer alone.
constexpr std::array DeveloperActions{actions::DevMenuCtrl,    actions::DevMenuShift,
                                      actions::DebugTimeDay,   actions::DebugTimeDusk,
                                      actions::DebugTimeNight, actions::DebugNextMap};
constexpr std::array Sides{ControlSide::KeyboardMouse, ControlSide::Gamepad};

std::vector<Binding> keysOf(const ControlRebinding& controls, std::string_view action) {
  return bindingsOf(controls.map(), action, ControlSide::KeyboardMouse);
}

Binding firstKey(const ControlRebinding& controls, std::string_view action) {
  return keysOf(controls, action).front();
}

std::vector<Binding> defaultControls() {
  std::vector<Binding> all;
  const ActionMap map = defaultActionMap();
  for (const ActionMap::Entry& entry : map.entries()) {
    all.insert(all.end(), entry.bindings.begin(), entry.bindings.end());
  }
  return all;
}

std::vector<std::string> holdersOf(const ControlRebinding& controls, const Binding& control) {
  std::vector<std::string> holders;
  for (const ActionMap::Entry& entry : controls.map().entries()) {
    if (std::ranges::contains(entry.bindings, control)) {
      holders.push_back(entry.action);
    }
  }
  std::ranges::sort(holders);
  return holders;
}

bool lost(const ControlRebinding& controls, std::string_view action, ControlSide side) {
  static const ActionMap defaults = defaultActionMap();
  return !bindingsOf(defaults, action, side).empty() &&
         bindingsOf(controls.map(), action, side).empty();
}

std::string lostActions(const ControlRebinding& controls) {
  std::string names;
  for (const ActionUse& use : actionUses()) {
    if (std::ranges::any_of(Sides,
                            [&](ControlSide side) { return lost(controls, use.action, side); })) {
      names.append(use.action).append(" ");
    }
  }
  return names;
}

} // namespace

TEST_CASE("every control of the default map has a name that reads back") {
  const ActionMap map = defaultActionMap();
  for (const ActionMap::Entry& entry : map.entries()) {
    for (const Binding& control : entry.bindings) {
      CAPTURE(entry.action);
      CAPTURE(controlName(control));
      CHECK(controlNamed(controlName(control)) == control);
    }
  }
  for (KeyCode key = 1; key < 512; ++key) {
    CAPTURE(key);
    CHECK((keyName(key).empty() ||
           controlNamed(controlName(KeyBinding{key})) == Binding{KeyBinding{key}}));
  }
}

TEST_CASE("every action of the default map says where it is read, but the developer's") {
  for (const ActionMap::Entry& entry : defaultActionMap().entries()) {
    CAPTURE(entry.action);
    const bool developer = std::ranges::contains(DeveloperActions, std::string_view{entry.action});
    CHECK((actionUse(entry.action) == nullptr) == developer);
  }
}

TEST_CASE("the default controls count as no clash") {
  ControlRebinding controls;
  for (const ActionUse& use : actionUses()) {
    if (!isRebindable(use.action)) {
      continue;
    }
    for (const Binding& control : defaultActionMap().bindings(use.action)) {
      CAPTURE(use.action);
      CAPTURE(controlName(control));
      CHECK(controls.rebind(use.action, control).kind == Kind::Bound);
      controls.resetAll();
    }
  }
}

TEST_CASE("a new control takes the place of the first of its side and leaves the rest") {
  ControlRebinding controls;
  CHECK(controls.rebind(actions::Confirm, KeyBinding{K}).kind == Kind::Bound);
  CHECK(keysOf(controls, actions::Confirm) ==
        std::vector<Binding>{KeyBinding{K}, KeyBinding{keys::Return}, KeyBinding{keys::F},
                             MouseBinding{MouseButton::Left}});
  CHECK(bindingsOf(controls.map(), actions::Confirm, ControlSide::Gamepad) ==
        std::vector<Binding>{GamepadButtonBinding{GamepadButton::South}});
  CHECK(controls.changed(actions::Confirm));
  CHECK_FALSE(controls.changed(actions::Cancel));

  // One of its own other keys only moves to the front.
  controls.resetAll();
  controls.rebind(actions::Confirm, KeyBinding{keys::Return});
  CHECK(keysOf(controls, actions::Confirm).size() == 4);
  CHECK(firstKey(controls, actions::Confirm) == Binding{KeyBinding{keys::Return}});
}

TEST_CASE("a control another action has in the same place is offered in exchange") {
  ControlRebinding controls;
  const Binding care = firstKey(controls, actions::Care);
  const Binding map = firstKey(controls, actions::WorldMap);

  const RebindOutcome taken = controls.rebind(actions::Care, map);
  CHECK(taken.kind == Kind::Taken);
  CHECK(taken.holders == std::vector<std::string>{std::string{actions::WorldMap}});
  CHECK(taken.swappable);
  CHECK_FALSE(controls.anyChanged());

  CHECK(controls.rebind(actions::Care, map, true).kind == Kind::Bound);
  CHECK(firstKey(controls, actions::Care) == map);
  CHECK(firstKey(controls, actions::WorldMap) == care);
}

TEST_CASE("the pad's face buttons change places, with every action they have") {
  using enum GamepadButton;
  for (const GamepadButton button : {East, West, North}) {
    const Binding wanted = GamepadButtonBinding{button};
    ControlRebinding controls;
    const std::vector<std::string> before = holdersOf(controls, wanted);
    REQUIRE(controls.rebind(actions::Confirm, wanted, true).kind == Kind::Bound);
    CHECK(holdersOf(controls, wanted) == std::vector<std::string>{std::string{actions::Confirm}});
    CHECK(holdersOf(controls, GamepadButtonBinding{South}) == before);

    REQUIRE(controls.rebind(actions::Confirm, GamepadButtonBinding{South}, true).kind ==
            Kind::Bound);
    CHECK_FALSE(controls.anyChanged());
  }
}

TEST_CASE("any key another action has can be exchanged") {
  for (const ActionUse& use : actionUses()) {
    if (!isRebindable(use.action)) {
      continue;
    }
    for (const Binding& control : defaultControls()) {
      ControlRebinding controls;
      const RebindOutcome outcome = controls.rebind(use.action, control);
      CAPTURE(use.action);
      CAPTURE(controlName(control));
      CHECK((sideOf(control) == ControlSide::Gamepad || outcome.kind != Kind::Taken ||
             outcome.swappable));
    }
  }
}

TEST_CASE("the same control may do two things in places that never meet") {
  ControlRebinding controls;
  const Binding stance = firstKey(controls, actions::BattleStanceDefend);
  CHECK(controls.rebind(actions::Care, KeyBinding{keys::Digit1}).kind == Kind::Bound);
  CHECK(controls.rebind(actions::MapHome, stance).kind == Kind::Taken); // the map walks with it
  CHECK(controls.rebind(actions::CardLook, KeyBinding{keys::Digit1}).kind == Kind::Bound);
}

TEST_CASE("the controls the game keeps for itself are refused") {
  ControlRebinding controls;
  const RebindOutcome arrows = controls.rebind(actions::Confirm, KeyBinding{keys::Up});
  CHECK(arrows.kind == Kind::Kept);
  CHECK_FALSE(arrows.swappable);
  CHECK(controls.rebind(actions::NavUp, KeyBinding{K}).kind == Kind::Kept);
  CHECK(
      controls
          .rebind(actions::Care, GamepadAxisBinding{.axis = GamepadAxis::LeftY, .direction = -1.0F})
          .kind != Kind::Bound);
  CHECK_FALSE(controls.anyChanged());
}

TEST_CASE("no exchange leaves an action without a control on a side it had one") {
  const std::vector<Binding> offered = defaultControls();
  for (const ActionUse& use : actionUses()) {
    if (!isRebindable(use.action)) {
      continue;
    }
    for (const Binding& control : offered) {
      ControlRebinding controls;
      controls.rebind(use.action, control, true);
      CAPTURE(use.action);
      CAPTURE(controlName(control));
      CHECK(lostActions(controls) == "");
    }
  }
}

TEST_CASE("a reset gives back the controls another action took meanwhile") {
  ControlRebinding controls;
  const Binding care = firstKey(controls, actions::Care);
  controls.rebind(actions::Care, firstKey(controls, actions::WorldMap), true);
  controls.reset(actions::Care);
  CHECK(firstKey(controls, actions::Care) == care);
  CHECK_FALSE(controls.anyChanged());

  controls.rebind(actions::Scoop, KeyBinding{K});
  controls.reset(actions::Care);
  CHECK(controls.changed(actions::Scoop));
  controls.resetAll();
  CHECK_FALSE(controls.anyChanged());
}

TEST_CASE("the changes read back as they were written") {
  ControlRebinding controls;
  CHECK(controls.changes(ControlSide::KeyboardMouse).empty());
  controls.rebind(actions::Care, KeyBinding{K});
  controls.rebind(actions::Confirm, MouseBinding{MouseButton::Middle});
  controls.rebind(actions::Care, GamepadButtonBinding{GamepadButton::LeftStick});
  CHECK(controls.changes(ControlSide::KeyboardMouse) ==
        "confirm=mouse:middle,key:enter,key:f,mouse:left care=key:k");

  ControlRebinding read;
  for (const ControlSide side : Sides) {
    read.apply(side, controls.changes(side));
    CHECK(read.changes(side) == controls.changes(side));
  }
}

TEST_CASE("what a settings file says wrong is left out") {
  ControlRebinding controls;
  controls.apply(ControlSide::KeyboardMouse,
                 "fly=key:k care=key:nothing,key:k scoop= confirm nav_up=key:j care2=key:l  "
                 "trade=gamepad:south");
  CHECK(controls.changes(ControlSide::KeyboardMouse) == "care=key:k");

  // Two actions of one place on the same key: the defaults come back.
  ControlRebinding clash;
  clash.apply(ControlSide::KeyboardMouse, "confirm=key:k cancel=key:k");
  CHECK_FALSE(firstKey(clash, actions::Confirm) == firstKey(clash, actions::Cancel));
}
