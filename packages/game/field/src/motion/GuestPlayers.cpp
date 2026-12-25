#include <Field.hpp>
#include <FieldGrid.hpp>
#include <GuestPlayers.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "motion/GroundMath.hpp"
#include "motion/GuestMotion.hpp"
#include "motion/PartnerClips.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Transform;

} // namespace

GuestPlayers::GuestPlayers(Field& field, const FieldBodies& bodies)
    : field_(&field), bodies_(&bodies) {}

bool GuestPlayers::setInput(PlayerId id, const FieldInput& input) {
  if (id == HostPlayerId) {
    field_->actors().host().setInput(input);
    return true;
  }
  auto* player = find(id);
  if (player == nullptr) {
    return false;
  }
  if (player->waitingAtWarp) {
    player->input = {};
    return true;
  }
  player->input = input;
  // A command received while the shared world holds players cannot be banked for later.
  if (input.cancelTarget || field_->stage().holds().worldHeld() ||
      glm::length(input.stick) > bodies_->rules.input.deadZone) {
    player->walk.target().clear();
  } else if (input.moveTarget) {
    const glm::vec3 position = bodies_->world->registry().get<Transform>(player->entity).position;
    player->walk.target().plan(*field_, position, *input.moveTarget, true);
  }
  return true;
}

core::Result<void> GuestPlayers::add(PlayerId id, assets::SpawnPoint spawn) {
  if (id == HostPlayerId || id >= MaxFieldPlayers) {
    return core::fail("field player id is not a guest's");
  }
  if (find(id) != nullptr) {
    return core::fail("field player id is already present");
  }
  if (field_->terrain().mapId().empty()) {
    return core::fail("enter a map before adding a field player");
  }
  if (!fitsOnGrid(field_->terrain().collision(), spawn.position, bodies_->rules.player.radius)) {
    return core::fail("field player spawn is outside free map cells");
  }
  if (spotTaken(*field_, spawn.position, id)) {
    return core::fail("field player spawn overlaps another body");
  }

  const scene::Entity entity = bodies_->world->create();
  entt::registry& registry = bodies_->world->registry();
  registry.emplace<Transform>(entity);
  scene::place(registry.get<Transform>(entity), spawn.position, spawn.yaw);
  registry.emplace<scene::ModelRef>(entity, bodies_->rules.player.model);
  registry.emplace<AnimationIntent>(entity);
  registry.emplace<scene::PlayerTag>(entity, id);
  GuestPlayer player;
  player.id = id;
  player.entity = entity;
  player.input.run = true;
  players_.push_back(std::move(player));
  return {};
}

core::Result<void> GuestPlayers::addNearHost(PlayerId id) {
  if (field_->terrain().mapId().empty()) {
    return core::fail("enter a map before adding a field player");
  }
  const std::optional<glm::vec3> spot = freeSpotNearHost(*field_, id);
  if (!spot) {
    return core::fail("no free spot near the host for a field player");
  }
  const glm::vec2 towardHost = ground(bodies_->playerPosition()) - ground(*spot);
  return add(
      id, {.position = *spot, .yaw = assets::yawOfDirection({towardHost.x, 0.0F, towardHost.y})});
}

bool GuestPlayers::remove(PlayerId id) {
  const auto player = std::ranges::find(players_, id, &GuestPlayer::id);
  if (player == players_.end()) {
    return false;
  }
  if (player->partner) {
    bodies_->world->destroy(player->partner->entity);
  }
  bodies_->world->destroy(player->entity);
  players_.erase(player);
  return true;
}

bool GuestPlayers::drive(PlayerId id, std::optional<CharacterState> state) {
  auto* player = find(id);
  if (player == nullptr) {
    return false;
  }
  player->driven = state;
  if (!state) {
    player->drivenPlacements.reset();
  }
  if (state) {
    player->input = {};
    player->walk.target().clear();
    player->waitingAtWarp = false;
  }
  return true;
}

void GuestPlayers::setArriving(PlayerId id, bool arriving) {
  if (auto* player = find(id); player != nullptr) {
    player->arriving = arriving;
  }
}

bool GuestPlayers::drivePartner(PlayerId id, std::optional<CharacterState> state) {
  auto* player = find(id);
  if (player == nullptr || !player->partner) {
    return false;
  }
  if (!state && player->drivenPartner) {
    const Transform& body = bodies_->world->registry().get<Transform>(player->entity);
    player->partner->follow.trail().forget(originalPointOf(body.position));
  }
  player->drivenPartner = state;
  return true;
}

std::optional<CharacterState> GuestPlayers::player(PlayerId id) const {
  if (id == HostPlayerId) {
    return field_->actors().host().state();
  }
  auto* player = find(id);
  if (player == nullptr) {
    return std::nullopt;
  }
  return characterStateOf(bodies_->world->registry(), player->entity);
}

core::Result<void> GuestPlayers::addPartner(PlayerId id, std::string model, float radius,
                                            assets::ClipMotions clips) {
  auto* player = find(id);
  if (player == nullptr) {
    return core::fail("field partner needs its player first");
  }
  if (!(radius > 0.0F)) {
    radius = bodies_->rules.partner.mover.radius;
  }
  entt::registry& registry = bodies_->world->registry();
  if (!player->partner) {
    const scene::Entity entity = bodies_->world->create();
    registry.emplace<Transform>(entity);
    registry.emplace<AnimationIntent>(entity);
    registry.emplace<scene::ModelRef>(entity, std::move(model));
    player->partner.emplace();
    player->partner->entity = entity;
    player->partner->radius = radius;
    player->partner->follow.setGestureWait(bodies_->rules.partner.gestureIdlePlays);
    placeGuestPartner(*field_, *player, *player->partner);
  } else {
    registry.emplace_or_replace<scene::ModelRef>(player->partner->entity, std::move(model));
    player->partner->radius = radius;
  }
  GuestPartner& partner = *player->partner;
  partner.follow.setRadius(static_cast<std::int32_t>(std::lround(radius)));
  partner.follow.setClips(clips.empty()
                              ? defaultPartnerClips(bodies_->rules.partner.mover,
                                                    bodies_->rules.transition.frameSeconds)
                              : std::move(clips));
  return {};
}

std::optional<CharacterState> GuestPlayers::partner(PlayerId id) const {
  if (id == HostPlayerId) {
    return field_->actors().partner().state();
  }
  auto* player = find(id);
  if (player == nullptr || !player->partner) {
    return std::nullopt;
  }
  return characterStateOf(bodies_->world->registry(), player->partner->entity);
}

std::optional<scene::Entity> GuestPlayers::partnerEntity(PlayerId id) const {
  if (id == HostPlayerId) {
    return bodies_->partner;
  }
  auto* player = find(id);
  if (player == nullptr || !player->partner) {
    return std::nullopt;
  }
  return player->partner->entity;
}

std::optional<scene::Entity> GuestPlayers::playerEntity(PlayerId id) const {
  if (id == HostPlayerId) {
    return bodies_->player;
  }
  auto* player = find(id);
  if (player == nullptr) {
    return std::nullopt;
  }
  return player->entity;
}

bool GuestPlayers::waitingAtWarp(PlayerId id) const {
  const auto* player = find(id);
  return player != nullptr && player->waitingAtWarp;
}

} // namespace dwe::game::field
