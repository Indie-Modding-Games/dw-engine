#include "field/battle/FighterViews.hpp"

#include <dwe/assets/model_data.hpp>
#include <dwe/scene/components.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "field/actors/ActorPoses.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/battle/BattleTypes.hpp"
#include "field/battle/BattleVisuals.hpp"
#include "field/camera/FieldCamera.hpp"
#include "field/scene/FieldCore.hpp"
#include "fighter_figure.hpp"

namespace dwe::app {

namespace {

constexpr float Percent = 100.0F;
constexpr float SignLift = 113.0F;

} // namespace

std::optional<glm::vec2> FighterViews::fighterFeetOnWindow(std::optional<std::int32_t> npc) const {
  const FieldActor* actor = cast_.fighterActor(npc);
  if (actor == nullptr) {
    return std::nullopt;
  }
  return fieldCamera_.worldToWindowFraction(
      core_.world.registry().get<scene::Transform>(actor->entity).position);
}

std::optional<glm::vec2> FighterViews::fighterNodeOnWindow(std::optional<std::int32_t> npc,
                                                           std::uint32_t node,
                                                           float rightward) const {
  const FieldActor* actor = cast_.fighterActor(npc);
  if (actor == nullptr) {
    return std::nullopt;
  }
  const std::optional<glm::vec3> point = actorPoses_.nodePoint(*actor, node, glm::vec3{0.0F});
  if (!point) {
    return std::nullopt;
  }
  // The view's first row is the camera's right in the world.
  const glm::mat4& view = core_.mapRenderer->camera().view();
  const glm::vec3 right{view[0][0], view[1][0], view[2][0]};
  return fieldCamera_.worldToWindowFraction(*point + (right * rightward));
}

std::optional<glm::vec2> FighterViews::playerNodeOnWindow(std::uint32_t node) const {
  const std::optional<glm::vec3> point =
      actorPoses_.nodePoint(*cast_.playerActor, node, glm::vec3{0.0F});
  if (!point) {
    return std::nullopt;
  }
  return fieldCamera_.worldToWindowFraction(*point);
}

bool FighterViews::fighterPlayedThrough(std::optional<std::int32_t> npc,
                                        const FighterFigure& figure) {
  const FieldActor* actor = cast_.fighterActor(npc);
  if (actor == nullptr || !actor->fighter) {
    return true;
  }
  return actor->fighter->clip == figure.clip && actor->fighter->starts == figure.starts &&
         actor->player->playedThrough();
}

const assets::ModelData* FighterViews::fighterModel(std::optional<std::int32_t> npc) const {
  const FieldActor* actor = cast_.fighterActor(npc);
  return actor != nullptr ? actor->model.get() : nullptr;
}

std::int32_t FighterViews::fighterEffectJoint(std::optional<std::int32_t> npc,
                                              std::int32_t joint) const {
  const FieldActor* actor = cast_.fighterActor(npc);
  if (actor == nullptr) {
    return joint;
  }
  const auto found = actor->effectJoints.find(joint);
  return found != actor->effectJoints.end() ? found->second : joint;
}

std::optional<std::span<const assets::NodeTransform>>
FighterViews::fighterPose(std::optional<std::int32_t> npc) const {
  const FieldActor* actor = cast_.fighterActor(npc);
  if (actor == nullptr) {
    return std::nullopt;
  }
  return actor->player->pose();
}

std::vector<glm::vec2> FighterViews::stunSignsOnWindow() const {
  std::vector<glm::vec2> signs;
  if (!battleVisualsState_.statusVisuals) {
    return signs;
  }
  for (const auto& slot : battleVisualsState_.statusVisuals->stuns()) {
    const std::optional<StatusAnchor> anchor =
        slot ? battleVisuals_.statusAnchor(slot->fighter) : std::nullopt;
    if (!anchor) {
      continue;
    }
    const glm::vec3 centre{anchor->feet.x,
                           static_cast<float>(anchor->body.height) * SignLift / Percent,
                           anchor->feet.z};
    if (const std::optional<glm::vec2> point = fieldCamera_.worldToWindowFraction(centre)) {
      signs.push_back(*point);
    }
  }
  return signs;
}

std::optional<std::vector<game::battle::BonePose>>
FighterViews::fighterEffectChain(std::optional<std::int32_t> npc, std::int32_t joint) const {
  const assets::ModelData* model = fighterModel(npc);
  const std::optional<std::span<const assets::NodeTransform>> pose = fighterPose(npc);
  if (model == nullptr || !pose) {
    return std::nullopt;
  }
  return boneChain(*model, *pose, static_cast<std::uint32_t>(fighterEffectJoint(npc, joint)));
}

} // namespace dwe::app
