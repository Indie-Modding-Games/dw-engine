#pragma once

#include <UiValue.hpp>

#include <cstdint>
#include <string>

namespace dwe::ui {

// Something a menu asks the app to do, such as {"quit"} or {"fullscreen", true}. The app decides
// what each means.
struct UiCommand {
  std::string name;
  UiValue value;
};

// What the player just did in a menu, for the app's feedback sounds: moved the focus (or a menu's
// own cursor), confirmed or backed out. A move that moves nothing and opening the menu give none,
// as in the original. A document's script adds the original boxes' own sounds with ui.cue: one
// opens (ui.c: createAnimatedUIBox) or starts closing (renderUIBoxAnim). The UI does not know what
// each sounds like.
enum class UiCue : std::uint8_t {
  Move,
  Confirm,
  Cancel,
  BoxOpen,
  BoxClose,
};

} // namespace dwe::ui
