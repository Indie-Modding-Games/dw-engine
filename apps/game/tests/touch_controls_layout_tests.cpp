// The touch buttons' layout (touch_controls.hpp): in every window shape and every state the buttons
// that show do not overlap, keep a finger's reach between them, stay inside the window, are big
// enough for a thumb, and over a menu stay clear of the menu's own content. Plus what each one
// sends.

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "touch_controls.hpp"

namespace dwe::app {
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
    {"cover 2092x1080", 2092.0F, 1080.0F, 2.625F},
    {"cover upright 1080x2092", 1080.0F, 2092.0F, 2.625F},
    {"inner 2208x1840", 2208.0F, 1840.0F, 2.375F},
    {"inner upright 1840x2208", 1840.0F, 2208.0F, 2.375F},
    {"phone 2400x1080", 2400.0F, 1080.0F, 2.75F},
    {"small 1280x720", 1280.0F, 720.0F, 2.0F},
    {"ds cover 2092x1080", 2092.0F, 1080.0F, 2.625F, true},
    {"ds inner 2208x1840", 2208.0F, 1840.0F, 2.375F, true},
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
    {"field, idle", true, TouchAction::Praise, false, false, {}},
    {"field, talk", true, TouchAction::Talk, false, false, {}},
    {"field, take", true, TouchAction::Accept, false, false, {}},
    {"field, fish", true, TouchAction::Fish, false, false, {}},
    {"field, fan open", true, TouchAction::Praise, false, true, {}},
    {"menu", false, TouchAction::Accept, false, false, {}},
    {"fight", false, TouchAction::Accept, true, false, {}},
    {"menu with Refresh", false, TouchAction::Accept, false, false, {GamepadButton::RightShoulder}},
    {"menu with three actions",
     false,
     TouchAction::Accept,
     false,
     false,
     {GamepadButton::RightShoulder, GamepadButton::West, GamepadButton::LeftShoulder}},
};

SDL_Event finger(SDL_EventType type, glm::vec2 point, const Window& window) {
  SDL_Event event{};
  event.type = type;
  event.tfinger.fingerID = 7;
  event.tfinger.x = point.x / window.width;
  event.tfinger.y = point.y / window.height;
  return event;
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
    for (const TouchControls::Control& control : controls.controls()) {
      if (control.command == "hub") {
        const glm::vec2 center = control.position + control.size * 0.5F;
        controls.handle(finger(SDL_EVENT_FINGER_DOWN, center, window), out);
        controls.handle(finger(SDL_EVENT_FINGER_UP, center, window), out);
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

std::vector<const TouchControls::Control*> shown(const TouchControls& controls) {
  std::vector<const TouchControls::Control*> out;
  for (const TouchControls::Control& control : controls.controls()) {
    if (controls.active(control)) {
      out.push_back(&control);
    }
  }
  return out;
}

// The empty space between two boxes: negative when they overlap.
float gapBetween(const TouchControls::Control& a, const TouchControls::Control& b) {
  const float x =
      std::max(a.position.x - (b.position.x + b.size.x), b.position.x - (a.position.x + a.size.x));
  const float y =
      std::max(a.position.y - (b.position.y + b.size.y), b.position.y - (a.position.y + a.size.y));
  return std::max(x, y);
}

std::string describe(const TouchControls::Control& control) {
  return control.command.empty() ? "button " + std::to_string(static_cast<int>(control.button))
                                 : control.command;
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
      for (const TouchControls::Control* control : shown(controls)) {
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
      for (const TouchControls::Control* control : shown(controls)) {
        CAPTURE(describe(*control));
        const float side = std::min(control->size.x, control->size.y) + controls.reach() * 2.0F;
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
    for (const TouchControls::Control* control : shown(take)) {
      big += (control->button == GamepadButton::South) ? 1 : 0;
      CHECK(control->button != GamepadButton::East);
    }
    CHECK(big == (window.ds ? 1 : 2));
    // In a fight Back, the hub and the bag show together.
    const TouchControls fight = laid(window, States[6]);
    int bag = 0;
    int back = 0;
    for (const TouchControls::Control* control : shown(fight)) {
      bag += control->command == "bagfight" ? 1 : 0;
      back += control->button == GamepadButton::East ? 1 : 0;
    }
    CHECK(bag == 1);
    CHECK(back == 1);
  }
}

TEST_CASE("the map button never shows, and Select and Start sit together at the top's middle") {
  for (const Window& window : Windows) {
    for (const State& state : States) {
      CAPTURE(std::string{window.name});
      CAPTURE(std::string{state.name});
      const TouchControls controls = laid(window, state);
      const TouchControls::Control* select = nullptr;
      const TouchControls::Control* start = nullptr;
      for (const TouchControls::Control& control : controls.controls()) {
        if (control.button == GamepadButton::LeftShoulder) {
          CHECK_FALSE(controls.active(control));
        }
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

bool touches(const TouchControls::Control& control, const Box& box, const Window& window) {
  return control.position.x < box.right * window.width &&
         control.position.x + control.size.x > box.left * window.width &&
         control.position.y < box.bottom * window.height &&
         control.position.y + control.size.y > box.top * window.height;
}

} // namespace

TEST_CASE("over Multiplayer > Search rooms the buttons stay clear of the menu and Refresh shows") {
  // The menu's content as the screen shows it, in parts of the window: the room list, the search
  // and code boxes with the Create and Search buttons under them, and the help bar under the list.
  const Box content[] = {
      {0.02F, 0.18F, 0.655F, 0.70F}, {0.67F, 0.25F, 0.98F, 0.70F}, {0.02F, 0.71F, 0.655F, 0.80F}};
  for (const Window& window : Windows) {
    if (window.ds) {
      continue;
    }
    CAPTURE(std::string{window.name});
    const TouchControls controls = laid(window, States[7]);
    bool refresh = false;
    bool back = false;
    bool accept = false;
    for (const TouchControls::Control* control : shown(controls)) {
      CAPTURE(describe(*control));
      refresh = refresh || control->command == "menu0";
      back = back || control->button == GamepadButton::East;
      accept = accept || control->command == "hub";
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
    for (const TouchControls::Control& control : controls.controls()) {
      n += TouchControls::menuIndex(control) >= 0 && controls.active(control) ? 1 : 0;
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
  for (const TouchControls::Control& control : controls.controls()) {
    if (TouchControls::menuIndex(control) == 0) {
      center = control.position + control.size * 0.5F;
    }
  }
  std::vector<platform::Event> out;
  controls.handle(finger(SDL_EVENT_FINGER_DOWN, center, window), out);
  controls.handle(finger(SDL_EVENT_FINGER_UP, center, window), out);
  REQUIRE(out.size() == 2);
  const auto* down = std::get_if<platform::GamepadButtonChanged>(&out[0]);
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
  const auto press = [&](const TouchControls::Control& control) {
    const glm::vec2 center = control.position + control.size * 0.5F;
    std::vector<platform::Event> out;
    controls.handle(finger(SDL_EVENT_FINGER_DOWN, center, window), out);
    controls.handle(finger(SDL_EVENT_FINGER_UP, center, window), out);
    REQUIRE_FALSE(out.empty());
    const auto* event = std::get_if<platform::GamepadButtonChanged>(&out.front());
    REQUIRE(event != nullptr);
    return event->button;
  };
  for (const TouchControls::Control& control : std::vector(controls.controls())) {
    if (!controls.active(control)) {
      continue;
    }
    if (control.button == GamepadButton::East) {
      CHECK(press(control) == GamepadButton::East);
    } else if (control.command == "hub") {
      CHECK(press(control) == GamepadButton::South);
    } else if (control.command == "bagfight") {
      CHECK(press(control) == GamepadButton::North);
    }
  }
}

TEST_CASE(
    "the actions a menu declares become pad buttons: shoulders first, never Accept, Back or the d-pad") {
  const input::ActionMap map = input::defaultActionMap();
  using Buttons = std::vector<GamepadButton>;
  // The help bar of Multiplayer > Search rooms: Accept, Back, Refresh (the next tab), Quick (the
  // previous tab), the menu.
  CHECK(TouchControls::buttonsOfActions(
            map, {"confirm", "cancel", "tab_next", "tab_previous", "menu"}) ==
        Buttons{GamepadButton::RightShoulder, GamepadButton::LeftShoulder, GamepadButton::North});
  // The order does not depend on the order the document declares them in.
  CHECK(TouchControls::buttonsOfActions(map, {"extra", "tab_next"}) ==
        Buttons{GamepadButton::RightShoulder, GamepadButton::West});
  // Each button once, even when two actions share it (`menu` and `alt` are both north).
  CHECK(TouchControls::buttonsOfActions(map, {"menu", "alt", "alt"}) ==
        Buttons{GamepadButton::North});
  // Nothing a touch already does, and nothing the map does not know.
  CHECK(
      TouchControls::buttonsOfActions(map, {"confirm", "cancel", "move_left", "no_such_action", ""})
          .empty());
  CHECK(TouchControls::buttonsOfActions(map, {}).empty());
  // Whatever it declares, setMenuActions keeps the room of the bottom row.
  TouchControls controls;
  controls.setMenuActions(
      TouchControls::buttonsOfActions(map, {"tab_next", "tab_previous", "extra", "menu"}));
  CHECK(controls.menuActions().size() == static_cast<std::size_t>(TouchControls::MaxMenuActions));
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
      controls.handle(finger(SDL_EVENT_FINGER_DOWN, leftHalf, window), out);
      CHECK(controls.stick().active);
      controls.handle(finger(SDL_EVENT_FINGER_UP, leftHalf, window), out);
    }
    // Over a menu it is the menu's: the stick stays down, the finger is free for the pointer.
    TouchControls controls = laid(window, States[7]);
    controls.setMenuOpen(true);
    std::vector<platform::Event> out;
    controls.handle(finger(SDL_EVENT_FINGER_DOWN, leftHalf, window), out);
    CHECK_FALSE(controls.stick().active);
    CHECK_FALSE(controls.holdsFinger());
    CHECK(out.empty());
    controls.handle(finger(SDL_EVENT_FINGER_UP, leftHalf, window), out);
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
      for (int index = 0; index < 3; ++index) {
        const TouchControls::Control* action = nullptr;
        for (const TouchControls::Control& control : controls.controls()) {
          action = TouchControls::menuIndex(control) == index ? &control : action;
        }
        REQUIRE(action != nullptr);
        REQUIRE(controls.active(*action));
        const glm::vec2 center = action->position + action->size * 0.5F;
        std::vector<platform::Event> out;
        controls.handle(finger(SDL_EVENT_FINGER_DOWN, center, window), out);
        CHECK_FALSE(controls.stick().active);
        REQUIRE(out.size() == 1);
        const auto* pressed = std::get_if<platform::GamepadButtonChanged>(&out[0]);
        REQUIRE(pressed != nullptr);
        CHECK(pressed->button == controls.menuActions()[static_cast<std::size_t>(index)]);
        controls.handle(finger(SDL_EVENT_FINGER_UP, center, window), out);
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
      const TouchControls::Control* back = nullptr;
      for (const TouchControls::Control* control : shown(controls)) {
        back = control->button == GamepadButton::East ? control : back;
      }
      REQUIRE(back != nullptr);
      for (const TouchControls::Control* other : shown(controls)) {
        if (other != back) {
          CAPTURE(describe(*other));
          // Not even a finger's reach of Back belongs to another button.
          CHECK(gapBetween(*back, *other) >= controls.reach() * 2.0F - 0.01F);
        }
      }
    }
  }
}

} // namespace dwe::app
