#pragma once

namespace dwe::app {

class BattleVisuals;
struct BattleVisualsState;
class EffectModels;
struct FieldCore;

class StatusModels {
public:
  StatusModels(FieldCore& core, EffectModels& effectModels, BattleVisuals& battleVisuals,
               BattleVisualsState& battleVisualsState)
      : core_(core), effectModels_(effectModels), battleVisuals_(battleVisuals),
        battleVisualsState_(battleVisualsState) {}
  void submitStatusModels();

private:
  FieldCore& core_;
  EffectModels& effectModels_;
  BattleVisuals& battleVisuals_;
  BattleVisualsState& battleVisualsState_;
};

} // namespace dwe::app
