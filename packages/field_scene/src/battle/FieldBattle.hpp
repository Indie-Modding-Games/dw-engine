#pragma once

#include <FieldFighters.hpp>

#include "battle/BattleVisualModels.hpp"
#include "battle/BattleVisualPrims.hpp"
#include "battle/BattleVisuals.hpp"
#include "battle/FighterViews.hpp"
#include "battle/StageFighters.hpp"
#include "battle/StatusBillboards.hpp"
#include "battle/StatusModels.hpp"

namespace dwe::app {

struct FieldCore;
struct FieldCast;
struct FieldParts;

struct FieldBattle {
  FieldBattle(FieldCore& core, FieldCast& cast, FieldParts& parts);
  BattleVisualsState battleVisualsState;
  FieldFighters fighters;
  StageFighters stageFighters;
  FighterViews fighterViews;
  BattleVisuals battleVisuals;
  StatusBillboards statusBillboards;
  StatusModels statusModels;
  BattleVisualModels battleVisualModels;
  BattleVisualPrims battleVisualPrims;
};

} // namespace dwe::app
