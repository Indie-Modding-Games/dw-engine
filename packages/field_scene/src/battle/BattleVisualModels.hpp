#pragma once

#include <BattleTypes.hpp>
#include <MapRenderer.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <utility>
#include <vector>

namespace dwe::app {

class ActorPoses;
class BattleVisuals;
struct BattleVisualsState;
class EffectModels;
class EffectSheets;
struct FieldCast;
struct FieldCore;

class BattleVisualModels {
public:
  BattleVisualModels(FieldCore& core, FieldCast& cast, ActorPoses& actorPoses,
                     EffectSheets& effectSheets, EffectModels& effectModels,
                     BattleVisuals& battleVisuals, BattleVisualsState& battleVisualsState)
      : core_(core), cast_(cast), actorPoses_(actorPoses), effectSheets_(effectSheets),
        effectModels_(effectModels), battleVisuals_(battleVisuals),
        battleVisualsState_(battleVisualsState) {}
  // The finisher's aura, the item burst, the stat disk and the
  // cure's rings (game::battle::StatusVisuals): their models, glows and the sparks and trails as
  // scene primitives.
  void submitBattleVisualModels();
  void addBattleVisualBillboards(std::vector<render::MapBillboard>& billboards);

private:
  void submitObjects(const EffectModelEntry& entry, glm::vec3 at,
                     const std::vector<std::pair<std::size_t, glm::mat4>>& objects, glm::vec3 tint);
  void submitObjects(const EffectModelEntry& entry, glm::vec3 at,
                     const std::vector<std::pair<std::size_t, glm::mat4>>& objects, float grey) {
    submitObjects(entry, at, objects, glm::vec3{grey});
  }
  void submitAuras();
  void submitBuffDisk();
  void submitBuffRings();
  FieldCore& core_;
  FieldCast& cast_;
  ActorPoses& actorPoses_;
  EffectSheets& effectSheets_;
  EffectModels& effectModels_;
  BattleVisuals& battleVisuals_;
  BattleVisualsState& battleVisualsState_;
  std::vector<glm::mat4> joints_;
};

} // namespace dwe::app
