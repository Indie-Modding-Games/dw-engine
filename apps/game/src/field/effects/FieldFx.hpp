#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "evolution/scene/EvolutionEffects.hpp"
#include "field/effects/FieldEffects.hpp"
#include "field/scene/FieldCore.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

class ActorPoses;
struct BattleVisualsState;
class FieldCamera;
struct FieldCast;
struct FieldCore;
class SceneImages;

// The first state of the field effects' rolls (libc rand's increment).
inline constexpr std::uint64_t FieldEffectsSeed = 0x3039;

struct FieldFxState {
  FieldEffects fieldEffects{FieldEffectsSeed};
  ObjectSmoke objectSmoke{FieldEffectsSeed};
  double objectSmokeSeconds = 0.0;
  std::optional<std::pair<std::uint32_t, glm::vec3>> partnerConditionPoint;
};

class FieldFx {
public:
  FieldFx(FieldCore& core, FieldCast& cast, ActorPoses& actorPoses, SceneImages& sceneImages,
          FieldCamera& fieldCamera, BattleVisualsState& battleVisualsState, FieldFxState& state)
      : core_(core), cast_(cast), actorPoses_(actorPoses), sceneImages_(sceneImages),
        fieldCamera_(fieldCamera), battleVisualsState_(battleVisualsState), state_(state) {}
  // Moves everything the map draws by `offset` background pixels (render::MapCamera::setShake).
  void setScreenShake(glm::vec2 offset) { core_.mapRenderer->view().setShake(offset); }
  // The original's number of the map shown (MapEntry::index), nothing for a map a pack added.
  [[nodiscard]] std::optional<std::int32_t> screenNumber() const;
  // The field's own clouds, sparks, healing particles and butterfly (field_effects.hpp): they
  // tick with the field's logic ticks, a frame of the original at a time, and go with the map.
  [[nodiscard]] FieldEffects& fieldEffects() { return state_.fieldEffects; }
  // overworld.c: createNinjamonEffect (story routine 38): the map's first 41 sprite objects drift
  // away as smoke for 60 frames, then hide.
  void startObjectSmoke();
  // Where the partner's condition effects hang now, in the world (effect_common.c:
  // translateConditionFXToEntity); nothing for a species without that point or with no partner.
  [[nodiscard]] std::optional<glm::vec3> partnerConditionPoint() const;
  // Where the partner's condition effects hang (effect_common.c: translateConditionFXToEntity
  // with CONDITION_FX_OFFSETS of its species): a node of its model and an offset in the node's
  // space, in the original's axes and units; set by the owner; nothing draws no butterfly.
  void setPartnerConditionPoint(std::optional<std::pair<std::uint32_t, glm::vec3>> point) {
    state_.partnerConditionPoint = point;
  }
  // The effects' frame as the last update drew it.
  [[nodiscard]] std::vector<ScenePrim> drawEffects();
  void advanceObjectSmoke(double seconds);

private:
  [[nodiscard]] FieldBattleParticles battleParticles() const;
  FieldCore& core_;
  FieldCast& cast_;
  ActorPoses& actorPoses_;
  SceneImages& sceneImages_;
  FieldCamera& fieldCamera_;
  BattleVisualsState& battleVisualsState_;
  FieldFxState& state_;
};

} // namespace dwe::app
