#pragma once

#include "loop/LinkTick.hpp"
#include "loop/MenuTick.hpp"
#include "loop/PlayStep.hpp"

namespace dwe::app {

struct AppCore;
struct AppGame;

// The tick's stages in the scheduler's phases: the menus (Input), the links (Network) and the
// game's step (Simulation).
struct TickStages {
  TickStages(AppCore& core, AppGame& game, FrameState& state, RemoteControl* control);

  MenuTick menu;
  LinkTick link;
  PlayStep play;
};

} // namespace dwe::app
