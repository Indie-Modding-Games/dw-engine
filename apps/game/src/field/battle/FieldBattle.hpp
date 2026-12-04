#pragma once

#include "field/battle/BattleVisualModels.hpp"
#include "field/battle/BattleVisualPrims.hpp"
#include "field/battle/BattleVisuals.hpp"
#include "field/battle/FieldFighters.hpp"
#include "field/battle/FighterViews.hpp"
#include "field/battle/StageFighters.hpp"
#include "field/battle/StatusBillboards.hpp"
#include "field/battle/StatusModels.hpp"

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
