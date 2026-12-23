#include <TouchMenuActionButtons.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "TouchControlsFixtures.hpp"

namespace dwe::input::touch {
namespace {

using namespace fixtures;

int shownMenuActions(const TouchControls& controls) {
  int n = 0;
  for (const Control& control : controls.frame().controls()) {
    n += control.kind == ControlKind::MenuAction && controls.active(control) ? 1 : 0;
  }
  return n;
}

const Control* menuAction(const TouchControls& controls, std::size_t slot) {
  const Control* action = nullptr;
  for (const Control& control : controls.frame().controls()) {
    action = isMenuAction(control, slot) ? &control : action;
  }
  return action;
}

void setMenuActions(TouchControls& controls, std::vector<GamepadButton> actions) {
  changeScene(controls, [&](TouchScene& scene) { scene.menuActions = std::move(actions); });
}

} // namespace

TEST_CASE("a menu action button shows only while the menu declares it") {
  const Window& window = Windows[2];
  TouchControls controls;
  controls.layout(window.width, window.height);
  changeScene(controls, [](TouchScene& scene) { scene.careShown = false; });
  CHECK(shownMenuActions(controls) == 0);
  setMenuActions(controls, {GamepadButton::RightShoulder, GamepadButton::West});
  CHECK(shownMenuActions(controls) == 2);
  // Never in the field, nor in a fight.
  changeScene(controls, [](TouchScene& scene) { scene.careShown = true; });
  CHECK(shownMenuActions(controls) == 0);
  changeScene(controls, [](TouchScene& scene) {
    scene.careShown = false;
    scene.battle = true;
  });
  CHECK(shownMenuActions(controls) == 0);
  changeScene(controls, [](TouchScene& scene) { scene.battle = false; });
  CHECK(shownMenuActions(controls) == 2);
  setMenuActions(controls, {});
  CHECK(shownMenuActions(controls) == 0);
}

TEST_CASE("the controls step aside for a screen with buttons of its own, but not in their panel") {
  for (const Window& window : Windows) {
    TouchControls controls = laid(window, {.name = "map",
                                           .care = false,
                                           .action = TouchAction::Accept,
                                           .battle = false,
                                           .fan = false,
                                           .menuActions = {GamepadButton::West}});
    changeScene(controls, [](TouchScene& scene) { scene.menuOpen = scene.ownButtons = true; });
    const auto shown =
        std::ranges::count_if(controls.frame().controls(),
                              [&](const Control& control) { return controls.active(control); });
    CHECK((shown > 0) == window.ds);
    std::vector<platform::Event> out;
    controls.handle(
        finger(FingerPhase::Down, {window.width - 40.0F, window.height - 40.0F}, window), out);
    CHECK((window.ds || !controls.holdsFinger()));
  }
}

TEST_CASE("a menu action button sends the button of the pad the menu declares") {
  const Window& window = Windows[2];
  TouchControls controls;
  controls.layout(window.width, window.height);
  setMenuActions(controls, {GamepadButton::RightShoulder});
  const Control* action = menuAction(controls, 0);
  REQUIRE(action != nullptr);
  std::vector<platform::Event> out;
  tap(controls, *action, window, out);
  REQUIRE(out.size() == 2);
  const auto* down = std::get_if<platform::GamepadButtonChanged>(out.data());
  const auto* up = std::get_if<platform::GamepadButtonChanged>(&out[1]);
  REQUIRE(down != nullptr);
  REQUIRE(up != nullptr);
  CHECK(down->button == GamepadButton::RightShoulder);
  CHECK(down->down);
  CHECK(up->button == GamepadButton::RightShoulder);
  CHECK_FALSE(up->down);
}

namespace {

// The pad button the first event of a tap on the control sends.
GamepadButton buttonOfTap(TouchControls& controls, const Control& control, const Window& window) {
  std::vector<platform::Event> out;
  tap(controls, control, window, out);
  REQUIRE_FALSE(out.empty());
  const auto* event = std::get_if<platform::GamepadButtonChanged>(&out.front());
  REQUIRE(event != nullptr);
  return event->button;
}

} // namespace

TEST_CASE("Back, Accept and the bag send the buttons of the pad that stand for them") {
  const Window& window = Windows[0];
  TouchControls controls = laid(window, States[6]);
  for (const Control& control : std::vector(controls.frame().controls())) {
    if (!controls.active(control)) {
      continue;
    }
    if (control.button == GamepadButton::East) {
      CHECK(buttonOfTap(controls, control, window) == GamepadButton::East);
    } else if (control.kind == ControlKind::Hub) {
      CHECK(buttonOfTap(controls, control, window) == GamepadButton::South);
    } else if (control.kind == ControlKind::FightBag) {
      CHECK(buttonOfTap(controls, control, window) == GamepadButton::North);
    }
  }
}

TEST_CASE(
    "the actions a menu declares become pad buttons: shoulders first, never Accept, Back or the d-pad") {
  const ActionMap map = defaultActionMap();
  using Buttons = std::vector<GamepadButton>;
  // The help bar of Multiplayer > Search rooms: Accept, Back, Refresh (the next tab), Quick (the
  // previous tab), the menu.
  CHECK(menuActionButtons(map, {"confirm", "cancel", "tab_next", "tab_previous", "menu"}) ==
        Buttons{GamepadButton::RightShoulder, GamepadButton::LeftShoulder, GamepadButton::North});
  // The order does not depend on the order the document declares them in.
  CHECK(menuActionButtons(map, {"extra", "tab_next"}) ==
        Buttons{GamepadButton::RightShoulder, GamepadButton::West});
  // Each button once, even when two actions share it (`menu` and `alt` are both north).
  CHECK(menuActionButtons(map, {"menu", "alt", "alt"}) == Buttons{GamepadButton::North});
  // Nothing a touch already does, and nothing the map does not know.
  CHECK(menuActionButtons(map, {"confirm", "cancel", "move_left", "no_such_action", ""}).empty());
  CHECK(menuActionButtons(map, {}).empty());
  // Whatever it declares, the controls keep the room of the bottom row.
  TouchControls controls;
  setMenuActions(controls, menuActionButtons(map, {"tab_next", "tab_previous", "extra", "menu"}));
  CHECK(controls.scene().menuActions.size() == static_cast<std::size_t>(MaxMenuActions));
}

TEST_CASE(
    "over a menu the stick does not start from a touch, so the tabs on the left half answer") {
  for (const Window& window : Windows) {
    if (window.ds) {
      continue;
    }
    CAPTURE(std::string{window.name});
    const glm::vec2 leftHalf{window.width * 0.25F, window.height * 0.5F};
    // In the field (and a fight) a touch off the buttons on the left half is the stick's.
    {
      TouchControls controls = laid(window, States[0]);
      std::vector<platform::Event> out;
      controls.handle(finger(FingerPhase::Down, leftHalf, window), out);
      CHECK(controls.stick().active);
      controls.handle(finger(FingerPhase::Up, leftHalf, window), out);
    }
    // Over a menu it is the menu's: the stick stays down, the finger is free for the pointer.
    TouchControls controls = laid(window, States[7]);
    changeScene(controls, [](TouchScene& scene) { scene.menuOpen = true; });
    std::vector<platform::Event> out;
    controls.handle(finger(FingerPhase::Down, leftHalf, window), out);
    CHECK_FALSE(controls.stick().active);
    CHECK_FALSE(controls.holdsFinger());
    CHECK(out.empty());
    controls.handle(finger(FingerPhase::Up, leftHalf, window), out);
    CHECK(out.empty());
  }
}

namespace {

// Touches the menu action of the slot: it sends its pad button and leaves the stick down.
void checkMenuActionPress(TouchControls& controls, std::size_t slot, const Window& window) {
  const Control* action = menuAction(controls, slot);
  REQUIRE(action != nullptr);
  REQUIRE(controls.active(*action));
  const glm::vec2 center = action->position + action->size * 0.5F;
  std::vector<platform::Event> out;
  controls.handle(finger(FingerPhase::Down, center, window), out);
  CHECK_FALSE(controls.stick().active);
  REQUIRE(out.size() == 1);
  const auto* pressed = std::get_if<platform::GamepadButtonChanged>(out.data());
  REQUIRE(pressed != nullptr);
  CHECK(pressed->button == controls.scene().menuActions[slot]);
  controls.handle(finger(FingerPhase::Up, center, window), out);
}

} // namespace

TEST_CASE("a menu action button answers on the left half too, with the stick on or off") {
  for (const Window& window : Windows) {
    if (window.ds) {
      continue;
    }
    CAPTURE(std::string{window.name});
    for (const bool menuOpen : {true, false}) {
      TouchControls controls = laid(window, States[8]);
      changeScene(controls, [&](TouchScene& scene) { scene.menuOpen = menuOpen; });
      for (std::size_t slot = 0; slot < 3; ++slot) {
        checkMenuActionPress(controls, slot, window);
      }
    }
  }
}

} // namespace dwe::input::touch
