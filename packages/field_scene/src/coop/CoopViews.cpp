#include "coop/CoopViews.hpp"

#include <Field.hpp>
#include <MapDocument.hpp>
#include <SceneComponents.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "actors/ActorPoses.hpp"
#include "actors/FieldCast.hpp"
#include "camera/FieldCamera.hpp"
#include "coop/CoopBody.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

std::vector<game::field::PlayerId> CoopViews::coopPlayers() const {
  std::vector<game::field::PlayerId> ids;
  for (const auto& [id, body] : cast_.coopBodies) {
    ids.push_back(id);
  }
  return ids;
}

std::optional<game::field::CharacterState>
CoopViews::coopDrawnPose(game::field::PlayerId id) const {
  const auto found = cast_.coopBodies.find(id);
  if (found == cast_.coopBodies.end() || !found->second.player || !found->second.shown) {
    return std::nullopt;
  }
  const auto& transform =
      core_.world.registry().get<scene::Transform>(found->second.player->entity);
  return game::field::CharacterState{.position = transform.position, .yaw = transform.yaw};
}

std::optional<glm::vec3> CoopViews::coopDrawnPartnerAt(game::field::PlayerId id) const {
  const CoopPartner* partner = cast_.coopPartnerOf(id);
  if (partner == nullptr || !partner->actor || !partner->shown) {
    return std::nullopt;
  }
  return core_.world.registry().get<scene::Transform>(partner->actor->entity).position;
}

std::optional<CoopStanding> CoopViews::coopStandingOf(game::field::PlayerId id) const {
  const auto player = core_.field->actors().guests().player(id);
  const auto partner = core_.field->actors().guests().partner(id);
  if (player && partner) {
    return CoopStanding{.player = player->position, .partner = partner->position};
  }
  const auto drawn = coopDrawnPose(id);
  const auto drawnPartner = coopDrawnPartnerAt(id);
  if (drawn && drawnPartner) {
    return CoopStanding{.player = drawn->position, .partner = *drawnPartner};
  }
  return std::nullopt;
}

std::optional<glm::vec2> CoopViews::coopHeadInWindow(game::field::PlayerId id) const {
  // A little over the player character's head: twice the lift publishPlayerPoint takes to its
  // waist, and some room for the tag (an estimate, not measured).
  constexpr float HeadLift = 300.0F;
  const auto found = cast_.coopBodies.find(id);
  if (found == cast_.coopBodies.end() || !found->second.player || !found->second.shown) {
    return std::nullopt;
  }
  const glm::vec3 feet =
      core_.world.registry().get<scene::Transform>(found->second.player->entity).position;
  return fieldCamera_.worldToWindowFraction(feet + glm::vec3{0.0F, HeadLift, 0.0F});
}

std::optional<glm::vec3> CoopViews::coopPlayerNodePoint(game::field::PlayerId id,
                                                        std::uint32_t node,
                                                        glm::vec3 offset) const {
  const auto found = cast_.coopBodies.find(id);
  if (found == cast_.coopBodies.end() || !found->second.player || !found->second.shown) {
    return std::nullopt;
  }
  return actorPoses_.nodePoint(*found->second.player, node, offset);
}

void CoopViews::moveCoopSelf(const std::string& mapId, std::optional<std::int32_t> exit,
                             assets::SpawnPoint at, bool reload, bool beside) {
  if (core_.field->terrain().mapId() == mapId && !core_.field->transition().mapChangePending() &&
      !reload) {
    coopArrival_.reset();
    // He may have been sitting on a figure the host gave to somebody else.
    game::field::PlayStage& stage = core_.field->stage();
    stage.ride().clear();
    stage.pushes().clear();
    at.position = stage.figures().besideFigures(at.position);
    core_.field->actors().spacing().placePlayerWithPartner(
        beside ? core_.field->actors().spacing().spotBeside(at) : at);
    return;
  }
  coopArrival_ = CoopArrival{.map = mapId, .at = at, .beside = beside};
  core_.field->transition().startScriptedMapChange(
      {.map = mapId, .exit = exit.value_or(0), .trigger = 0, .arrivalSection = std::nullopt}, true);
}

std::optional<CoopArrival> CoopViews::claimArrival(std::string_view map) {
  std::optional<CoopArrival> arrival = std::exchange(coopArrival_, std::nullopt);
  if (arrival && arrival->map != map) {
    return std::nullopt;
  }
  return arrival;
}

} // namespace dwe::app
