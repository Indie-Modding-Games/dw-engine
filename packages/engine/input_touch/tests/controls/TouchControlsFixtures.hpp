#pragma once

#include <TouchControls.hpp>
#include <TouchPad.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace dwe::input::touch::fixtures {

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
inline const Window Windows[] = {
    {.name = "cover 2092x1080", .width = 2092.0F, .height = 1080.0F, .density = 2.625F},
    {.name = "cover upright 1080x2092", .width = 1080.0F, .height = 2092.0F, .density = 2.625F},
    {.name = "inner 2208x1840", .width = 2208.0F, .height = 1840.0F, .density = 2.375F},
    {.name = "inner upright 1840x2208", .width = 1840.0F, .height = 2208.0F, .density = 2.375F},
    {.name = "phone 2400x1080", .width = 2400.0F, .height = 1080.0F, .density = 2.75F},
    {.name = "small 1280x720", .width = 1280.0F, .height = 720.0F, .density = 2.0F},
    {.name = "small upright 720x1280", .width = 720.0F, .height = 1280.0F, .density = 2.0F},
    {.name = "narrow cover 2316x904", .width = 2316.0F, .height = 904.0F, .density = 2.625F},
    {.name = "tablet 2560x1600", .width = 2560.0F, .height = 1600.0F, .density = 2.0F},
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

inline glm::vec4 areaOf(const Window& window) {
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

inline const State States[] = {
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

inline FingerEvent finger(FingerPhase phase, glm::vec2 point, const Window& window) {
  return {.phase = phase, .id = 7, .at = point / glm::vec2{window.width, window.height}};
}

// The control of a kind, or none.
inline const Control* controlOf(const TouchControls& controls, ControlKind kind) {
  const std::vector<Control>& all = controls.frame().controls();
  const auto found = std::ranges::find(all, kind, &Control::kind);
  return found == all.end() ? nullptr : &*found;
}

// Touches a control's center and lifts the finger, as a tap.
inline void tap(TouchControls& controls, const Control& control, const Window& window,
                std::vector<platform::Event>& out) {
  const glm::vec2 center = control.position + control.size * 0.5F;
  controls.handle(finger(FingerPhase::Down, center, window), out);
  controls.handle(finger(FingerPhase::Up, center, window), out);
}

// Changes what the game shows, keeping the rest.
template <typename Change>
void changeScene(TouchControls& controls, Change change) {
  TouchScene scene = controls.scene();
  change(scene);
  controls.setScene(std::move(scene));
}

// A layout in a state, the fan opened by touching the hub as a player does.
inline TouchControls laid(const Window& window, const State& state,
                          glm::vec4 insets = glm::vec4{0.0F}) {
  TouchControls controls;
  controls.frame().setArea(areaOf(window), insets);
  controls.layout(window.width, window.height);
  controls.setScene({.action = state.action,
                     .careShown = state.care,
                     .battle = state.battle,
                     .menuActions = state.menuActions});
  if (state.fan) {
    std::vector<platform::Event> out;
    if (const Control* hub = controlOf(controls, ControlKind::Hub)) {
      tap(controls, *hub, window, out);
    }
    // (In the DS format the hub is the action button only: the panel holds the care entries.)
    if (!window.ds) {
      REQUIRE(controls.fanOpen());
    }
  }
  return controls;
}

// Calls check with the layout of every state in every window (the DS ones too when withDs).
template <typename Check>
void forEachLayout(bool withDs, Check check) {
  for (const Window& window : Windows) {
    for (const State& state : States) {
      if (window.ds && !withDs) {
        continue;
      }
      CAPTURE(std::string{window.name});
      CAPTURE(std::string{state.name});
      check(window, state, laid(window, state));
    }
  }
}

inline std::vector<const Control*> shown(const TouchControls& controls) {
  std::vector<const Control*> out;
  for (const Control& control : controls.frame().controls()) {
    if (controls.active(control)) {
      out.push_back(&control);
    }
  }
  return out;
}

// The empty space between two boxes: negative when they overlap.
inline float gapBetween(const Control& a, const Control& b) {
  const float x =
      std::max(a.position.x - (b.position.x + b.size.x), b.position.x - (a.position.x + a.size.x));
  const float y =
      std::max(a.position.y - (b.position.y + b.size.y), b.position.y - (a.position.y + a.size.y));
  return std::max(x, y);
}

inline std::string describe(const Control& control) {
  return "kind " + std::to_string(static_cast<int>(control.kind)) + " slot " +
         std::to_string(control.slot);
}

inline bool isMenuAction(const Control& control, std::size_t slot) {
  return control.kind == ControlKind::MenuAction && control.slot == slot;
}

} // namespace dwe::input::touch::fixtures
