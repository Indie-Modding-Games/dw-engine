#include <dwe/input/touch/controls/menu_action_buttons.hpp>
#include <dwe/input/touch/controls/touch_controls.hpp>
#include <dwe/input/touch/controls/touch_pad.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <variant>
#include <vector>

namespace dwe::input::touch {
namespace {

using platform::GamepadButton;

struct Window {
  const char* name;
  float width;
  float height;
  // Pixels per dp of the device the shape stands for (a 48 dp target is 48 * density pixels).
  float density;
  // The DS format's lower half, or empty for the whole window.
  bool ds = false;
};

// The Pixel Fold: the cover screen, the inner screen (both ways) and a DS split of each; plus a
// phone, a small window and a wide one.
const Window Windows[] = {
    {.name = "cover 2092x1080", .width = 2092.0F, .height = 1080.0F, .density = 2.625F},
    {.name = "cover upright 1080x2092", .width = 1080.0F, .height = 2092.0F, .density = 2.625F},
    {.name = "inner 2208x1840", .width = 2208.0F, .height = 1840.0F, .density = 2.375F},
    {.name = "inner upright 1840x2208", .width = 1840.0F, .height = 2208.0F, .density = 2.375F},
    {.name = "phone 2400x1080", .width = 2400.0F, .height = 1080.0F, .density = 2.75F},
    {.name = "small 1280x720", .width = 1280.0F, .height = 720.0F, .density = 2.0F},
    {.name = "ds cover 2092x1080",
     .width = 2092.0F,
     .height = 1080.0F,
     .density = 2.625F,
     .ds = true},
    {.name = "ds inner 2208x1840",
     .width = 2208.0F,
     .height = 1840.0F,
     .density = 2.375F,
     .ds = true},
};

glm::vec4 areaOf(const Window& window) {
  // The lower half, below the hinge strip (ds_layout.hpp): the same split the game makes.
  return window.ds ? glm::vec4{0.0F, window.height * 0.5F, window.width, window.height * 0.5F}
                   : glm::vec4{0.0F};
}

struct State {
  const char* name;
  bool care;
  TouchAction action;
  bool battle;
  bool fan;
  std::vector<GamepadButton> menuActions;
};

const State States[] = {
    {.name = "field, idle",
     .care = true,
     .action = TouchAction::Praise,
     .battle = false,
     .fan = false,
     .menuActions = {}},
    {.name = "field, talk",
     .care = true,
     .action = TouchAction::Talk,
     .battle = false,
     .fan = false,
     .menuActions = {}},
    {.name = "field, take",
     .care = true,
     .action = TouchAction::Accept,
     .battle = false,
     .fan = false,
     .menuActions = {}},
    {.name = "field, fish",
     .care = true,
     .action = TouchAction::Fish,
     .battle = false,
     .fan = false,
     .menuActions = {}},
    {.name = "field, fan open",
     .care = true,
     .action = TouchAction::Praise,
     .battle = false,
     .fan = true,
     .menuActions = {}},
    {.name = "menu",
     .care = false,
     .action = TouchAction::Accept,
     .battle = false,
     .fan = false,
     .menuActions = {}},
    {.name = "fight",
     .care = false,
     .action = TouchAction::Accept,
     .battle = true,
     .fan = false,
     .menuActions = {}},
    {.name = "menu with Refresh",
     .care = false,
     .action = TouchAction::Accept,
     .battle = false,
     .fan = false,
     .menuActions = {GamepadButton::RightShoulder}},
    {.name = "menu with three actions",
     .care = false,
     .action = TouchAction::Accept,
     .battle = false,
     .fan = false,
     .menuActions = {GamepadButton::RightShoulder, GamepadButton::West,
                     GamepadButton::LeftShoulder}},
};

FingerEvent finger(FingerPhase phase, glm::vec2 point, const Window& window) {
  return {.phase = phase, .id = 7, .at = point / glm::vec2{window.width, window.height}};
}

// A layout in a state, the fan opened by touching the hub as a player does.
TouchControls laid(const Window& window, const State& state) {
  TouchControls controls;
  controls.setArea(areaOf(window));
  controls.layout(window.width, window.height);
  controls.setCareShown(state.care);
  controls.setAction(state.action);
  controls.setBattle(state.battle);
  controls.setMenuActions(state.menuActions);
  if (state.fan) {
    std::vector<platform::Event> out;
    for (const Control& control : controls.controls()) {
      if (control.kind == ControlKind::Hub) {
        const glm::vec2 center = control.position + control.size * 0.5F;
        controls.handle(finger(FingerPhase::Down, center, window), out);
        controls.handle(finger(FingerPhase::Up, center, window), out);
        break;
      }
    }
    // (In the DS format the hub is the action button only: the panel holds the care entries.)
    if (!window.ds) {
      REQUIRE(controls.fanOpen());
    }
  }
  return controls;
}

std::vector<const Control*> shown(const TouchControls& controls) {
  std::vector<const Control*> out;
  for (const Control& control : controls.controls()) {
    if (controls.active(control)) {
      out.push_back(&control);
    }
  }
  return out;
}

// The empty space between two boxes: negative when they overlap.
float gapBetween(const Control& a, const Control& b) {
  const float x =
      std::max(a.position.x - (b.position.x + b.size.x), b.position.x - (a.position.x + a.size.x));
  const float y =
      std::max(a.position.y - (b.position.y + b.size.y), b.position.y - (a.position.y + a.size.y));
  return std::max(x, y);
}

std::string describe(const Control& control) {
  return "kind " + std::to_string(static_cast<int>(control.kind)) + " slot " +
         std::to_string(control.slot);
}

bool isMenuAction(const Control& control, std::size_t slot) {
  return control.kind == ControlKind::MenuAction && control.slot == slot;
}

} // namespace

TEST_CASE(
    "touch buttons never overlap and keep a finger's reach apart, in every state and window") {
  for (const Window& window : Windows) {
    for (const State& state : States) {
      CAPTURE(std::string{window.name});
      CAPTURE(std::string{state.name});
      const TouchControls controls = laid(window, state);
      const auto buttons = shown(controls);
      // (The DS panel's field has no buttons at rest: care and entries are the panel's.)
      if (!window.ds) {
        REQUIRE_FALSE(buttons.empty());
      }
      for (std::size_t i = 0; i < buttons.size(); ++i) {
        for (std::size_t j = i + 1; j < buttons.size(); ++j) {
          CAPTURE(describe(*buttons[i]));
          CAPTURE(describe(*buttons[j]));
          CHECK(gapBetween(*buttons[i], *buttons[j]) >= controls.reach() * 2.0F - 0.01F);
        }
      }
    }
  }
}

TEST_CASE("touch buttons stay inside the window's area (the DS panel's, in the DS format)") {
  for (const Window& window : Windows) {
    for (const State& state : States) {
      CAPTURE(std::string{window.name});
      CAPTURE(std::string{state.name});
      const TouchControls controls = laid(window, state);
      const glm::vec4 area =
          window.ds ? areaOf(window) : glm::vec4{0.0F, 0.0F, window.width, window.height};
      for (const Control* control : shown(controls)) {
        CAPTURE(describe(*control));
        CHECK(control->position.x >= area.x);
        CHECK(control->position.y >= area.y);
        CHECK(control->position.x + control->size.x <= area.x + area.z);
        CHECK(control->position.y + control->size.y <= area.y + area.w);
      }
    }
  }
}

TEST_CASE("every touch button, with a finger's reach, is at least a 48 dp target") {
  for (const Window& window : Windows) {
    // The DS panel is half a window high: its buttons follow its height, a known smaller size.
    if (window.ds) {
      continue;
    }
    for (const State& state : States) {
      CAPTURE(std::string{window.name});
      CAPTURE(std::string{state.name});
      const TouchControls controls = laid(window, state);
      for (const Control* control : shown(controls)) {
        CAPTURE(describe(*control));
        const float side = std::min(control->size.x, control->size.y) + (controls.reach() * 2.0F);
        CHECK(side >= 48.0F * window.density);
      }
    }
  }
}

TEST_CASE("the contextual bubble, the hub and the bag trade places without meeting Back") {
  for (const Window& window : Windows) {
    CAPTURE(std::string{window.name});
    // Both the hub and the bubble show in the field with something to take; Back does not (the fan
    // is closed).
    const TouchControls take = laid(window, States[2]);
    int big = 0;
    for (const Control* control : shown(take)) {
      big += (control->button == GamepadButton::South) ? 1 : 0;
      CHECK(control->button != GamepadButton::East);
    }
    CHECK(big == (window.ds ? 1 : 2));
    // In a fight Back, the hub and the bag show together.
    const TouchControls fight = laid(window, States[6]);
    int bag = 0;
    int back = 0;
    for (const Control* control : shown(fight)) {
      bag += control->kind == ControlKind::FightBag ? 1 : 0;
      back += control->button == GamepadButton::East ? 1 : 0;
    }
    CHECK(bag == 1);
    CHECK(back == 1);
  }
}

TEST_CASE("there is no map button, and Select and Start sit together at the top's middle") {
  for (const Window& window : Windows) {
    for (const State& state : States) {
      CAPTURE(std::string{window.name});
      CAPTURE(std::string{state.name});
      const TouchControls controls = laid(window, state);
      const Control* select = nullptr;
      const Control* start = nullptr;
      for (const Control& control : controls.controls()) {
        CHECK(control.button != GamepadButton::LeftShoulder);
        if (control.button == GamepadButton::Back && controls.active(control)) {
          select = &control;
        }
        if (control.button == GamepadButton::Start && controls.active(control)) {
          start = &control;
        }
      }
      if (window.ds) {
        CHECK(select == nullptr);
        CHECK(start == nullptr);
        continue;
      }
      REQUIRE(select != nullptr);
      REQUIRE(start != nullptr);
      const float middle = (select->position.x + start->position.x + start->size.x) * 0.5F;
      CHECK(middle == doctest::Approx(window.width * 0.5F).epsilon(0.001));
      CHECK(select->position.y == start->position.y);
      CHECK(select->position.y < window.height * 0.15F);
    }
  }
}

namespace {

struct Box {
  float left, top, right, bottom; // parts of the window
};

bool touches(const Control& control, const Box& box, const Window& window) {
  return control.position.x < box.right * window.width &&
         control.position.x + control.size.x > box.left * window.width &&
         control.position.y < box.bottom * window.height &&
         control.position.y + control.size.y > box.top * window.height;
}

} // namespace

TEST_CASE("over Multiplayer > Search rooms the buttons stay clear of the menu and Refresh shows") {
  // The menu's content as the screen shows it, in parts of the window: the room list, the search
  // and code boxes with the Create and Search buttons under them, and the help bar under the list.
  const Box content[] = {{.left = 0.02F, .top = 0.18F, .right = 0.655F, .bottom = 0.70F},
                         {.left = 0.67F, .top = 0.25F, .right = 0.98F, .bottom = 0.70F},
                         {.left = 0.02F, .top = 0.71F, .right = 0.655F, .bottom = 0.80F}};
  for (const Window& window : Windows) {
    if (window.ds) {
      continue;
    }
    CAPTURE(std::string{window.name});
    const TouchControls controls = laid(window, States[7]);
    bool refresh = false;
    bool back = false;
    bool accept = false;
    for (const Control* control : shown(controls)) {
      CAPTURE(describe(*control));
      refresh = refresh || (control->kind == ControlKind::MenuAction && control->slot == 0);
      back = back || control->button == GamepadButton::East;
      accept = accept || control->kind == ControlKind::Hub;
      for (const Box& box : content) {
        // The help bar's place is known only from the inner screen's capture (aspect about 1.2):
        // wide windows are checked against the room list and the right column only, and need the
        // device's eyes for the bar.
        if (&box == &content[2] && window.width / window.height > 1.5F) {
          continue;
        }
        // Select and Start are the top's; every other button must leave the menu's content free.
        if (control->button != GamepadButton::Back && control->button != GamepadButton::Start) {
          CHECK_FALSE(touches(*control, box, window));
        }
      }
    }
    CHECK(refresh);
    CHECK(back);
    CHECK(accept);
    // The resting stick hint would cover the help bar: it is not drawn over a menu.
    CHECK_FALSE(controls.stickShown());
  }
}

TEST_CASE(
    "a menu action button shows only while the menu declares it and sends that button of the pad") {
  const Window& window = Windows[2];
  TouchControls controls;
  controls.layout(window.width, window.height);
  controls.setCareShown(false);
  const auto count = [&] {
    int n = 0;
    for (const Control& control : controls.controls()) {
      n += control.kind == ControlKind::MenuAction && controls.active(control) ? 1 : 0;
    }
    return n;
  };
  CHECK(count() == 0);
  controls.setMenuActions({GamepadButton::RightShoulder, GamepadButton::West});
  CHECK(count() == 2);
  // Never in the field, nor in a fight.
  controls.setCareShown(true);
  CHECK(count() == 0);
  controls.setCareShown(false);
  controls.setBattle(true);
  CHECK(count() == 0);
  controls.setBattle(false);
  CHECK(count() == 2);
  controls.setMenuActions({});
  CHECK(count() == 0);

  controls.setMenuActions({GamepadButton::RightShoulder});
  glm::vec2 center{};
  for (const Control& control : controls.controls()) {
    if (isMenuAction(control, 0)) {
      center = control.position + control.size * 0.5F;
    }
  }
  std::vector<platform::Event> out;
  controls.handle(finger(FingerPhase::Down, center, window), out);
  controls.handle(finger(FingerPhase::Up, center, window), out);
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

TEST_CASE("Back, Accept and the bag send the buttons of the pad that stand for them") {
  const Window& window = Windows[0];
  TouchControls controls = laid(window, States[6]);
  const auto press = [&](const Control& control) {
    const glm::vec2 center = control.position + control.size * 0.5F;
    std::vector<platform::Event> out;
    controls.handle(finger(FingerPhase::Down, center, window), out);
    controls.handle(finger(FingerPhase::Up, center, window), out);
    REQUIRE_FALSE(out.empty());
    const auto* event = std::get_if<platform::GamepadButtonChanged>(&out.front());
    REQUIRE(event != nullptr);
    return event->button;
  };
  for (const Control& control : std::vector(controls.controls())) {
    if (!controls.active(control)) {
      continue;
    }
    if (control.button == GamepadButton::East) {
      CHECK(press(control) == GamepadButton::East);
    } else if (control.kind == ControlKind::Hub) {
      CHECK(press(control) == GamepadButton::South);
    } else if (control.kind == ControlKind::FightBag) {
      CHECK(press(control) == GamepadButton::North);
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
  // Whatever it declares, setMenuActions keeps the room of the bottom row.
  TouchControls controls;
  controls.setMenuActions(menuActionButtons(map, {"tab_next", "tab_previous", "extra", "menu"}));
  CHECK(controls.menuActions().size() == static_cast<std::size_t>(MaxMenuActions));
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
    controls.setMenuOpen(true);
    std::vector<platform::Event> out;
    controls.handle(finger(FingerPhase::Down, leftHalf, window), out);
    CHECK_FALSE(controls.stick().active);
    CHECK_FALSE(controls.holdsFinger());
    CHECK(out.empty());
    controls.handle(finger(FingerPhase::Up, leftHalf, window), out);
    CHECK(out.empty());
  }
}

TEST_CASE("a menu action button answers on the left half too, with the stick on or off") {
  for (const Window& window : Windows) {
    if (window.ds) {
      continue;
    }
    CAPTURE(std::string{window.name});
    for (const bool menuOpen : {true, false}) {
      TouchControls controls = laid(window, States[8]);
      controls.setMenuOpen(menuOpen);
      for (std::size_t index = 0; index < 3; ++index) {
        const Control* action = nullptr;
        for (const Control& control : controls.controls()) {
          action = isMenuAction(control, index) ? &control : action;
        }
        REQUIRE(action != nullptr);
        REQUIRE(controls.active(*action));
        const glm::vec2 center = action->position + action->size * 0.5F;
        std::vector<platform::Event> out;
        controls.handle(finger(FingerPhase::Down, center, window), out);
        CHECK_FALSE(controls.stick().active);
        REQUIRE(out.size() == 1);
        const auto* pressed = std::get_if<platform::GamepadButtonChanged>(out.data());
        REQUIRE(pressed != nullptr);
        CHECK(pressed->button == controls.menuActions()[index]);
        controls.handle(finger(FingerPhase::Up, center, window), out);
      }
    }
  }
}

TEST_CASE(
    "Back shows over a menu and with the fan open, and neither the bag nor the fan covers it") {
  for (const Window& window : Windows) {
    if (window.ds) {
      continue;
    }
    for (const State* state : {&States[4], &States[5], &States[6], &States[7], &States[8]}) {
      CAPTURE(std::string{window.name});
      CAPTURE(std::string{state->name});
      const TouchControls controls = laid(window, *state);
      const Control* back = nullptr;
      for (const Control* control : shown(controls)) {
        back = control->button == GamepadButton::East ? control : back;
      }
      REQUIRE(back != nullptr);
      for (const Control* other : shown(controls)) {
        if (other != back) {
          CAPTURE(describe(*other));
          // Not even a finger's reach of Back belongs to another button.
          CHECK(gapBetween(*back, *other) >= controls.reach() * 2.0F - 0.01F);
        }
      }
    }
  }
}

} // namespace dwe::input::touch
