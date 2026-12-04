#include <dwe/game/field/field.hpp>
#include <dwe/game/field/grid.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "motion/GroundMath.hpp"
#include "motion/PartnerClips.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Transform;

} // namespace

bool Field::setInput(PlayerId id, const FieldInput& input) {
  if (id == HostPlayerId) {
    setInput(input);
    return true;
  }
  auto* player = otherPlayer(id);
  if (player == nullptr) {
    return false;
  }
  if (player->fieldPlayer.waitingAtWarp) {
    player->fieldPlayer.input = {};
    return true;
  }
  player->fieldPlayer.input = input;
  // A command received while the shared world holds players cannot be banked for later.
  if (input.cancelTarget || worldHeld() || glm::length(input.stick) > rules_.input.deadZone) {
    player->fieldPlayer.moveTarget.reset();
    player->fieldPlayer.path.clear();
    player->fieldPlayer.pathStallSeconds = 0.0F;
  } else if (input.moveTarget) {
    const glm::vec3 position =
        world_->registry().get<Transform>(player->fieldPlayer.entity).position;
    player->fieldPlayer.pathStallSeconds = 0.0F;
    planPath(player->fieldPlayer.moveTarget, player->fieldPlayer.path, position, *input.moveTarget,
             true);
  }
  return true;
}

core::Result<void> Field::addPlayer(PlayerId id, assets::SpawnPoint spawn) {
  if (id == HostPlayerId || id >= MaxFieldPlayers) {
    return core::fail("field player id is not a guest's");
  }
  if (std::ranges::any_of(otherPlayers_, [id](const PlayerRuntime& player) {
        return player.fieldPlayer.id == id;
      })) {
    return core::fail("field player id is already present");
  }
  if (mapId_.empty()) {
    return core::fail("enter a map before adding a field player");
  }
  if (!fitsOnGrid(collision_, spawn.position, rules_.player.radius)) {
    return core::fail("field player spawn is outside free map cells");
  }
  if (spotTaken(spawn.position, id)) {
    return core::fail("field player spawn overlaps another body");
  }

  const scene::Entity entity = world_->create();
  entt::registry& registry = world_->registry();
  registry.emplace<Transform>(entity);
  scene::place(registry.get<Transform>(entity), spawn.position, spawn.yaw);
  registry.emplace<scene::ModelRef>(entity, rules_.player.model);
  registry.emplace<AnimationIntent>(entity);
  registry.emplace<scene::PlayerTag>(entity, id);
  PlayerRuntime player;
  player.fieldPlayer.id = id;
  player.fieldPlayer.entity = entity;
  player.fieldPlayer.input.run = true;
  otherPlayers_.push_back(std::move(player));
  return {};
}

core::Result<void> Field::addPlayerNearHost(PlayerId id) {
  if (mapId_.empty()) {
    return core::fail("enter a map before adding a field player");
  }
  const std::optional<glm::vec3> spot = freeSpotNearHost(id);
  if (!spot) {
    return core::fail("no free spot near the host for a field player");
  }
  const glm::vec2 towardHost =
      ground(world_->registry().get<Transform>(player_).position) - ground(*spot);
  return addPlayer(
      id, {.position = *spot, .yaw = assets::yawOfDirection({towardHost.x, 0.0F, towardHost.y})});
}

bool Field::removePlayer(PlayerId id) {
  const auto player = std::ranges::find(otherPlayers_, id, &Field::playerIdOf);
  if (player == otherPlayers_.end()) {
    return false;
  }
  if (player->partner) {
    world_->destroy(player->partner->entity);
  }
  world_->destroy(player->fieldPlayer.entity);
  otherPlayers_.erase(player);
  return true;
}

bool Field::drivePlayer(PlayerId id, std::optional<CharacterState> state) {
  auto* player = otherPlayer(id);
  if (player == nullptr) {
    return false;
  }
  player->driven = state;
  if (!state) {
    player->drivenPlacements.reset();
  }
  if (state) {
    player->fieldPlayer.input = {};
    player->fieldPlayer.moveTarget.reset();
    player->fieldPlayer.path.clear();
    player->fieldPlayer.waitingAtWarp = false;
  }
  return true;
}

bool Field::drivePartner(PlayerId id, std::optional<CharacterState> state) {
  auto* player = otherPlayer(id);
  if (player == nullptr || !player->partner) {
    return false;
  }
  if (!state && player->drivenPartner) {
    const Transform& body = world_->registry().get<Transform>(player->fieldPlayer.entity);
    player->partner->follow.forgetTrail(originalPointOf(body.position));
  }
  player->drivenPartner = state;
  return true;
}

std::optional<PlayedClip> Field::scriptedClipOf(scene::Entity entity) const {
  const auto* scripted = world_->registry().try_get<const ScriptedActor>(entity);
  if (scripted == nullptr || !scripted->clip) {
    return std::nullopt;
  }
  return PlayedClip{.clip = *scripted->clip, .starts = scripted->starts};
}

void Field::showOwnerClip(scene::Entity entity, std::optional<PlayedClip> clip) {
  entt::registry& registry = world_->registry();
  if (clip) {
    auto& scripted = registry.get_or_emplace<ScriptedActor>(entity);
    scripted.clip = clip->clip;
    scripted.starts = clip->starts;
    return;
  }
  if (const auto* scripted = registry.try_get<const ScriptedActor>(entity);
      scripted != nullptr && scripted->velocity == glm::vec3{0.0F}) {
    registry.remove<ScriptedActor>(entity);
  }
}

void Field::placeDrivenPlayers() {
  entt::registry& registry = world_->registry();
  for (PlayerRuntime& player : otherPlayers_) {
    if (player.drivenPartner && player.partner) {
      OtherPartner& partner = *player.partner;
      Transform& transform = registry.get<Transform>(partner.entity);
      transform.position = player.drivenPartner->position;
      transform.yaw = player.drivenPartner->yaw;
      partner.follow.place(originalPointOf(transform.position),
                           assets::yawToOriginal(transform.yaw));
      partner.motion = player.drivenPartner->motion;
      registry.get<AnimationIntent>(partner.entity) = {.motion = partner.motion,
                                                       .speedScale = 1.0F};
    }
    if (!player.driven) {
      continue;
    }
    Transform& transform = registry.get<Transform>(player.fieldPlayer.entity);
    if (player.drivenPlacements && *player.drivenPlacements != player.driven->placements) {
      scene::place(transform, player.driven->position, player.driven->yaw);
    } else {
      transform.position = player.driven->position;
      transform.yaw = player.driven->yaw;
    }
    player.drivenPlacements = player.driven->placements;
    player.motion = player.driven->motion;
    registry.get<AnimationIntent>(player.fieldPlayer.entity) = {.motion = player.driven->motion,
                                                                .speedScale = 1.0F};
  }
}

std::optional<CharacterState> Field::player(PlayerId id) const {
  if (id == HostPlayerId) {
    return player();
  }
  auto* player = otherPlayer(id);
  if (player == nullptr) {
    return std::nullopt;
  }
  const entt::registry& registry = world_->registry();
  const Transform& transform = registry.get<Transform>(player->fieldPlayer.entity);
  return CharacterState{.position = transform.position,
                        .yaw = transform.yaw,
                        .motion = registry.get<AnimationIntent>(player->fieldPlayer.entity).motion,
                        .placements = transform.placements};
}

core::Result<void> Field::addPartner(PlayerId id, std::string model, float radius,
                                     assets::ClipMotions clips) {
  auto* player = otherPlayer(id);
  if (player == nullptr) {
    return core::fail("field partner needs its player first");
  }
  if (!(radius > 0.0F)) {
    radius = rules_.partner.mover.radius;
  }
  entt::registry& registry = world_->registry();
  if (!player->partner) {
    const scene::Entity entity = world_->create();
    registry.emplace<Transform>(entity);
    registry.emplace<AnimationIntent>(entity);
    registry.emplace<scene::ModelRef>(entity, std::move(model));
    player->partner.emplace();
    player->partner->entity = entity;
    player->partner->radius = radius;
    player->partner->follow.setGestureWait(rules_.partner.gestureIdlePlays);
    placeOtherPartner(*player, *player->partner);
  } else {
    registry.emplace_or_replace<scene::ModelRef>(player->partner->entity, std::move(model));
    player->partner->radius = radius;
  }
  OtherPartner& partner = *player->partner;
  partner.follow.setRadius(static_cast<std::int32_t>(std::lround(radius)));
  partner.follow.setClips(
      clips.empty() ? defaultPartnerClips(rules_.partner.mover, rules_.transition.frameSeconds)
                    : std::move(clips));
  return {};
}

std::optional<CharacterState> Field::partner(PlayerId id) const {
  if (id == HostPlayerId) {
    return partner();
  }
  auto* player = otherPlayer(id);
  if (player == nullptr || !player->partner) {
    return std::nullopt;
  }
  const entt::registry& registry = world_->registry();
  const Transform& transform = registry.get<Transform>(player->partner->entity);
  return CharacterState{.position = transform.position,
                        .yaw = transform.yaw,
                        .motion = registry.get<AnimationIntent>(player->partner->entity).motion,
                        .placements = transform.placements};
}

std::optional<scene::Entity> Field::partnerEntity(PlayerId id) const {
  if (id == HostPlayerId) {
    return partner_;
  }
  auto* player = otherPlayer(id);
  if (player == nullptr || !player->partner) {
    return std::nullopt;
  }
  return player->partner->entity;
}

std::optional<scene::Entity> Field::playerEntity(PlayerId id) const {
  if (id == HostPlayerId) {
    return player_;
  }
  auto* player = otherPlayer(id);
  if (player == nullptr) {
    return std::nullopt;
  }
  return player->fieldPlayer.entity;
}

bool Field::waitingAtWarp(PlayerId id) const {
  const auto* player = otherPlayer(id);
  return player != nullptr && player->fieldPlayer.waitingAtWarp;
}

Field::PlayerRuntime* Field::otherPlayer(PlayerId id) {
  const auto found = std::ranges::find(otherPlayers_, id, &Field::playerIdOf);
  return found != otherPlayers_.end() ? &*found : nullptr;
}

const Field::PlayerRuntime* Field::otherPlayer(PlayerId id) const {
  const auto found = std::ranges::find(otherPlayers_, id, &Field::playerIdOf);
  return found != otherPlayers_.end() ? &*found : nullptr;
}

} // namespace dwe::game::field
