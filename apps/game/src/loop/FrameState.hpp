#pragma once

#include <cstdint>

namespace dwe::app {

// The run's loop between its stages: whether it goes on, the ticks run, and this frame's time.
struct FrameState {
  bool running = true;
  std::uint64_t ticksRun = 0;
  // A route run with the control channel ends without closing the game: the channel goes on.
  bool routeOver = false;
  // Whether the pad's Select opened the pause menu on its options page: a settings press closes it
  // then, and only then.
  bool optionsDirect = false;
  // Whether the player asked for a bug report this frame (report_bug).
  bool reportAsked = false;
  // Whether the window lost its focus this frame (auto pause opens Start's pause).
  bool focusLost = false;
  // Whether the player asked for a screenshot this frame (screenshot).
  bool screenshotAsked = false;
  // Whether the player is writing in a text field: the letters are text.
  bool typing = false;
  double frameSeconds = 0.0;
  int ticks = 0;
  double gameSeconds = 0.0;
  // A quick battle (battle_speed.hpp) runs each of the clock's ticks as this many of the fight's.
  int ticksPerTick = 1;
  float drawAlpha = 0.0F;
  // A stage took this tick whole (a movie, the questions, the pause): the later ones skip it.
  bool tickHeld = false;
};

} // namespace dwe::app
