#pragma once

#include "battle/screen/BattleCoopState.hpp"
#include "battle/screen/BattleFightState.hpp"
#include "battle/screen/BattleScreenDesc.hpp"
#include "battle/screen/BattleShowState.hpp"

namespace dwe::app {

// Everything the battle screen keeps between ticks, by part.
struct BattleScreenState {
  BattleScreenDesc desc;
  BattleFight fight;
  BattleCoopState coop;
  BattleHudState hud;
  BattleOpeningState opening;
  BattleLeaveState leave;
  BattleVictoryState victory;
  BattleThrowState throws;
};

} // namespace dwe::app
