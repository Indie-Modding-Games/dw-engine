#include "field/battle/BattleVisuals.hpp"

#include <dwe/game/battle/status_visuals.hpp>

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "field/actors/ActorPoses.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/battle/BattleGlide.hpp"
#include "field/battle/BattleTypes.hpp"

namespace dwe::app {

namespace {

using game::battle::StatusVisuals;

} // namespace

void BattleVisuals::setStatusVisuals(std::optional<game::battle::StatusVisuals> visuals,
                                     std::vector<StatusBody> bodies) {
  // A new frame keeps the last one's to draw from, the hit particles' too (setHitParticles comes
  // next, so hitParticles_ still holds the last frame's); a tick with no frame keeps both; a new
  // battle or a jump keeps none.
  const auto frames = [](const std::optional<game::battle::StatusVisuals>& shown) {
    return shown ? std::optional<std::int64_t>{shown->frames()} : std::nullopt;
  };
  const std::optional<std::int64_t> now = frames(visuals);
  const std::optional<std::int64_t> last = frames(state_.statusVisuals);
  if (now && last && *now == *last + 1) {
    state_.statusVisualsFrom = std::move(state_.statusVisuals);
    state_.hitParticlesFrom = state_.hitParticles;
    state_.visualsSeconds = 0.0;
  } else if (!now || !last || *now != *last) {
    state_.statusVisualsFrom.reset();
    state_.hitParticlesFrom.reset();
    state_.visualsSeconds = BattleFrameSeconds;
  }
  state_.statusVisuals = std::move(visuals);
  state_.statusBodies = std::move(bodies);
}

const game::battle::StatusVisuals* BattleVisuals::lastStatusFrame() const {
  return state_.visualsProgress < 1.0F && state_.statusVisualsFrom ? &*state_.statusVisualsFrom
                                                                   : nullptr;
}

std::optional<StatusAnchor> BattleVisuals::statusAnchor(std::size_t fighter) const {
  if (fighter >= state_.statusBodies.size()) {
    return std::nullopt;
  }
  const StatusBody& body = state_.statusBodies[fighter];
  const FieldActor* actor = cast_.fighterActor(body.npc);
  if (actor == nullptr) {
    return std::nullopt;
  }
  const glm::vec3 feet = actorPoses_.heldPlace(*actor).position;
  // translateConditionFXToEntity: the node of CONDITION_FX_OFFSETS with its offset turned by the
  // node's matrix; a species without one (a pack's new species) hangs them over its height.
  const glm::vec3 top = feet + glm::vec3{0.0F, static_cast<float>(body.height), 0.0F};
  const std::optional<glm::vec3> condition =
      body.conditionFx
          ? actorPoses_.nodePoint(*actor, body.conditionFx->first, body.conditionFx->second)
          : std::nullopt;
  return StatusAnchor{.feet = feet, .condition = condition.value_or(top), .body = body};
}

} // namespace dwe::app
