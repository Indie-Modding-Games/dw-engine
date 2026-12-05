#include "field/scene/FieldAdapters.hpp"

#include <utility>

#include "field/actors/FieldActors.hpp"
#include "field/map/MapEntry.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

void FieldActorsAdapter::playPartnerClip(std::optional<std::uint32_t> clip, bool moves) {
  actors_.partnerSceneClip.playPartnerClip(clip, moves);
}

void FieldActorsAdapter::playPartnerClipOnce(std::uint32_t clip) {
  actors_.partnerSceneClip.playPartnerClipOnce(clip);
}

bool FieldActorsAdapter::partnerClipFinished() const {
  return actors_.partnerSceneClip.partnerClipFinished();
}

double FieldActorsAdapter::partnerClipFramesLeft() const {
  return actors_.partnerSceneClip.partnerClipFramesLeft();
}

void FieldActorsAdapter::setPlayerClip(std::optional<std::uint32_t> clip) {
  actors_.playerSceneClip.setPlayerClip(clip);
}

void FieldActorsAdapter::playPlayerSceneClip(std::optional<std::uint32_t> clip) {
  actors_.playerSceneClip.playPlayerSceneClip(clip);
}

bool FieldActorsAdapter::playerClipPlaying() const {
  return actors_.playerSceneClip.playerClipPlaying();
}

bool FieldActorsAdapter::playerClipPlayedThrough() const {
  return actors_.playerSceneClip.playerClipPlayedThrough();
}

void FieldActorsAdapter::setPlayerYaw(float yaw) {
  actors_.actorPoses.setPlayerYaw(yaw);
}

void FieldActorsAdapter::setEntityYaw(scene::Entity entity, float yaw) {
  actors_.actorPoses.setEntityYaw(entity, yaw);
}

std::optional<glm::vec3> FieldActorsAdapter::playerNodePoint(std::uint32_t node,
                                                             glm::vec3 offset) const {
  return actors_.actorPoses.playerNodePoint(node, offset);
}

std::optional<glm::vec3> FieldActorsAdapter::entityNodePoint(scene::Entity entity,
                                                             std::uint32_t node,
                                                             glm::vec3 offset) const {
  return actors_.actorPoses.entityNodePoint(entity, node, offset);
}

core::Result<void> FieldWarpsAdapter::enterOriginalMap(std::int32_t index, std::int32_t exit) {
  return entry_.enterOriginalMap(index, exit);
}

core::Result<void> FieldWarpsAdapter::reloadMap(std::optional<std::int32_t> exit) {
  return entry_.reloadMap(exit);
}

void FieldWarpsAdapter::startScriptedMapChange(game::field::MapChange change, bool showName) {
  core_.field->transition().startScriptedMapChange(std::move(change), showName);
}

} // namespace dwe::app
