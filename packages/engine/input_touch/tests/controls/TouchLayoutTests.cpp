#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "TouchControlsFixtures.hpp"

namespace dwe::input::touch {
namespace {

using namespace fixtures;

// Every pair of buttons leaves a finger's reach on each side free.
void checkReachApart(const std::vector<const Control*>& buttons, float reach) {
  for (std::size_t i = 0; i < buttons.size(); ++i) {
    for (std::size_t j = i + 1; j < buttons.size(); ++j) {
      CAPTURE(describe(*buttons[i]));
      CAPTURE(describe(*buttons[j]));
      CHECK(gapBetween(*buttons[i], *buttons[j]) >= reach * 2.0F - 0.01F);
    }
  }
}

} // namespace

TEST_CASE(
    "touch buttons never overlap and keep a finger's reach apart, in every state and window") {
  forEachLayout(true,
                [](const Window& window, const State& /*state*/, const TouchControls& controls) {
                  const auto buttons = shown(controls);
                  // (The DS panel's field has no buttons at rest: care and entries are the
                  // panel's.)
                  if (!window.ds) {
                    REQUIRE_FALSE(buttons.empty());
                  }
                  checkReachApart(buttons, controls.frame().reach());
                });
}

TEST_CASE("touch buttons stay inside the window's area (the DS panel's, in the DS format)") {
  forEachLayout(
      true, [](const Window& window, const State& /*state*/, const TouchControls& controls) {
        const glm::vec4 area =
            window.ds ? areaOf(window) : glm::vec4{0.0F, 0.0F, window.width, window.height};
        for (const Control* control : shown(controls)) {
          CAPTURE(describe(*control));
          CHECK(control->position.x >= area.x);
          CHECK(control->position.y >= area.y);
          CHECK(control->position.x + control->size.x <= area.x + area.z);
          CHECK(control->position.y + control->size.y <= area.y + area.w);
        }
      });
}

TEST_CASE("touch buttons and the stick stay clear of a cut-out on any side") {
  // Left, top, right, bottom; a camera's cut-out is 24 to 48 dp deep.
  constexpr float CutOut = 48.0F;
  const std::vector<glm::vec4> cutOuts{{CutOut, 0.0F, 0.0F, 0.0F},
                                       {0.0F, CutOut, 0.0F, 0.0F},
                                       {0.0F, 0.0F, CutOut, 0.0F},
                                       {0.0F, 0.0F, 0.0F, CutOut},
                                       {CutOut, CutOut, CutOut, CutOut}};
  forEachLayout(true, [&](const Window& window, const State& state, const TouchControls& /*bare*/) {
    for (const glm::vec4& sides : cutOuts) {
      const glm::vec4 insets = sides * window.density;
      const TouchControls controls = laid(window, state, insets);
      const auto buttons = shown(controls);
      for (const Control* control : buttons) {
        CAPTURE(describe(*control));
        CHECK(control->position.x >= insets.x);
        CHECK(control->position.y >= insets.y);
        CHECK(control->position.x + control->size.x <= window.width - insets.z);
        CHECK(control->position.y + control->size.y <= window.height - insets.w);
      }
      checkReachApart(buttons, controls.frame().reach());
      if (controls.stickShown()) {
        CHECK(controls.stick().center.x - controls.stick().radius >= insets.x);
        CHECK(controls.stick().center.y + controls.stick().radius <= window.height - insets.w);
      }
    }
  });
}

TEST_CASE("a cut-out that comes and goes lays the buttons out again") {
  const Window& phone = Windows[4];
  TouchControls controls = laid(phone, States[0]);
  const glm::vec2 before = controlOf(controls, ControlKind::Hub)->position;
  controls.frame().setArea(areaOf(phone), {0.0F, 0.0F, 120.0F, 0.0F});
  controls.layout(phone.width, phone.height);
  CHECK(controlOf(controls, ControlKind::Hub)->position.x < before.x);
  controls.frame().setArea(areaOf(phone));
  controls.layout(phone.width, phone.height);
  CHECK(controlOf(controls, ControlKind::Hub)->position == before);
}

TEST_CASE("every touch button, with a finger's reach, is at least a 48 dp target") {
  // The DS panel is half a window high: its buttons follow its height, a known smaller size.
  forEachLayout(false,
                [](const Window& window, const State& /*state*/, const TouchControls& controls) {
                  for (const Control* control : shown(controls)) {
                    CAPTURE(describe(*control));
                    const float side = std::min(control->size.x, control->size.y) +
                                       (controls.frame().reach() * 2.0F);
                    CHECK(side >= 48.0F * window.density);
                  }
                });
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

namespace {

// The shown control that stands for a pad button.
const Control* shownButton(const TouchControls& controls, GamepadButton button) {
  const Control* found = nullptr;
  for (const Control& control : controls.frame().controls()) {
    if (control.button == button && controls.active(control)) {
      found = &control;
    }
  }
  return found;
}

} // namespace

TEST_CASE("there is no map button, and Select and Start sit together at the top's middle") {
  forEachLayout(
      true, [](const Window& window, const State& /*state*/, const TouchControls& controls) {
        for (const Control& control : controls.frame().controls()) {
          CHECK(control.button != GamepadButton::LeftShoulder);
        }
        const Control* select = shownButton(controls, GamepadButton::Back);
        const Control* start = shownButton(controls, GamepadButton::Start);
        if (window.ds) {
          CHECK(select == nullptr);
          CHECK(start == nullptr);
          return;
        }
        REQUIRE(select != nullptr);
        REQUIRE(start != nullptr);
        const float middle = (select->position.x + start->position.x + start->size.x) * 0.5F;
        CHECK(middle == doctest::Approx(window.width * 0.5F).epsilon(0.001));
        CHECK(select->position.y == start->position.y);
        CHECK(select->position.y < window.height * 0.15F);
      });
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

// The menu's content as the screen shows it, in parts of the window: the room list, the search
// and code boxes with the Create and Search buttons under them, and the help bar under the list.
const Box SearchRoomsContent[] = {{.left = 0.02F, .top = 0.18F, .right = 0.655F, .bottom = 0.70F},
                                  {.left = 0.67F, .top = 0.25F, .right = 0.98F, .bottom = 0.70F},
                                  {.left = 0.02F, .top = 0.71F, .right = 0.655F, .bottom = 0.80F}};

// Select and Start are the top's; every other button must leave the menu's content free.
void checkClearOfContent(const Control& control, const Window& window) {
  if (control.button == GamepadButton::Back || control.button == GamepadButton::Start) {
    return;
  }
  for (const Box& box : SearchRoomsContent) {
    // The help bar's place is known only from the inner screen's capture (aspect about 1.2):
    // wide windows are checked against the room list and the right column only, and need the
    // device's eyes for the bar.
    if (&box == &SearchRoomsContent[2] && window.width / window.height > 1.5F) {
      continue;
    }
    CHECK_FALSE(touches(control, box, window));
  }
}

} // namespace

TEST_CASE("over Multiplayer > Search rooms the buttons stay clear of the menu and Refresh shows") {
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
      checkClearOfContent(*control, window);
    }
    CHECK(refresh);
    CHECK(back);
    CHECK(accept);
    // The resting stick hint would cover the help bar: it is not drawn over a menu.
    CHECK_FALSE(controls.stickShown());
  }
}

namespace {

// Not even a finger's reach of the control belongs to another button.
void checkReachAround(const Control& control, const TouchControls& controls) {
  for (const Control* other : shown(controls)) {
    if (other == &control) {
      continue;
    }
    CAPTURE(describe(*other));
    CHECK(gapBetween(control, *other) >= controls.frame().reach() * 2.0F - 0.01F);
  }
}

} // namespace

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
      const Control* back = shownButton(controls, GamepadButton::East);
      REQUIRE(back != nullptr);
      checkReachAround(*back, controls);
    }
  }
}

} // namespace dwe::input::touch
