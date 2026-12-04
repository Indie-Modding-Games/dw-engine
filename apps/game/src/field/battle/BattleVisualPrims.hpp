#pragma once

#include <dwe/rhi/bindless.hpp>

#include <vector>

#include "scene_prims.hpp"

namespace dwe::app {

class ActorPoses;
struct SparkPainter;
class BattleVisuals;
struct BattleVisualsState;
struct FieldCast;
struct FieldCore;
class SceneImages;

class BattleVisualPrims {
public:
  BattleVisualPrims(FieldCore& core, FieldCast& cast, ActorPoses& actorPoses,
                    BattleVisuals& battleVisuals, SceneImages& sceneImages,
                    BattleVisualsState& battleVisualsState)
      : core_(core), cast_(cast), actorPoses_(actorPoses), battleVisuals_(battleVisuals),
        sceneImages_(sceneImages), battleVisualsState_(battleVisualsState) {}
  void addBattleVisualPrims(std::vector<ScenePrim>& prims);
  // battle_effect.c: BTL_renderAuraProjectile: the flattened fighters' shots.
  void addFlattenedShotPrims(std::vector<ScenePrim>& prims);

private:
  void addAuraSparks(const SparkPainter& spark);
  void addRingSparks(const SparkPainter& spark);
  void addTrails(std::vector<ScenePrim>& prims, const ScenePrimFrame& frame, rhi::TextureId sheet);
  FieldCore& core_;
  FieldCast& cast_;
  ActorPoses& actorPoses_;
  BattleVisuals& battleVisuals_;
  SceneImages& sceneImages_;
  BattleVisualsState& battleVisualsState_;
};

} // namespace dwe::app
