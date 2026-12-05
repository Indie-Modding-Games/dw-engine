#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldGrid.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

#include "motion/Bodies.hpp"
#include "motion/FollowFrame.hpp"
#include "motion/GroundMath.hpp"
#include "motion/GuestMotion.hpp"
#include "motion/PartnerClips.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

PartnerFollow::Frame withFixedRandom(PartnerFollow::Frame frame) {
  if (!frame.randomBelow) {
    frame.randomBelow = [](std::int32_t) { return 0; };
  }
  return frame;
}

void moveGuest(Field& field, GuestPlayer& player, float seconds) {
  if (player.driven) {
    return;
  }
  const FieldBodies& bodies = field.bodies();
  entt::registry& registry = bodies.world->registry();
  Transform& transform = registry.get<Transform>(player.entity);
  const assets::MapCollision& collision = field.terrain().collision();
  if (!player.waitingAtWarp &&
      field.triggers().warpsOn(
          collision.trigger(assets::originalCellAt(transform.position)).value_or(0))) {
    player.waitingAtWarp = true;
  }
  if (player.waitingAtWarp) {
    player.input = {};
    player.walk.target().clear();
    player.walk.motion() = Motion::Idle;
    registry.get<AnimationIntent>(player.entity) = {};
    return;
  }
  const FieldRules& rules = bodies.rules;
  const float deadZone = rules.input.deadZone;
  const std::int32_t frames = player.walk.takeFrames(seconds, rules.transition.frameSeconds,
                                                     player.walk.wants(player.input, deadZone));
  WalkStep step = stickStep(field.stage().camera(), player.input, deadZone);
  if (glm::length(player.input.stick) <= deadZone && player.walk.target().active()) {
    step = {.run = player.input.run, .followPath = true};
  }
  for (std::int32_t frame = 0; frame < frames; ++frame) {
    player.walk.step(field, transform, step, {});
  }
  registry.get<AnimationIntent>(player.entity) = {.motion = player.walk.motion(),
                                                  .speedScale = 1.0F};
}

void restartGuest(GuestPlayer& player, entt::registry& registry, float frame) {
  player.walk.restart(frame);
  registry.get<AnimationIntent>(player.entity) = {};
}

} // namespace

void placeGuestPartner(Field& field, const GuestPlayer& player, GuestPartner& partner) {
  const FieldBodies& bodies = field.bodies();
  entt::registry& registry = bodies.world->registry();
  const Transform& body = registry.get<Transform>(player.entity);
  const float spacing = bodies.rules.player.radius + partner.radius + 25.0F;
  const glm::vec3 behind = -assets::forwardOfYaw(body.yaw);
  constexpr std::array<float, 8> Turns{0.0F, 0.25F, -0.25F, 0.5F, 0.125F, -0.125F, 0.375F, -0.375F};
  glm::vec3 place = body.position;
  for (const float turn : Turns) {
    const float angle = turn * Turn;
    const glm::vec3 direction{(behind.x * std::cos(angle)) - (behind.z * std::sin(angle)), 0.0F,
                              (behind.x * std::sin(angle)) + (behind.z * std::cos(angle))};
    const glm::vec3 candidate = body.position + (direction * spacing);
    if (fitsOnGrid(field.terrain().collision(), candidate, partner.radius)) {
      place = candidate;
      break;
    }
  }
  const glm::vec2 towardPlayer = ground(body.position) - ground(place);
  const float yaw = glm::length(towardPlayer) > 0.0F
                        ? assets::yawOfDirection({towardPlayer.x, 0.0F, towardPlayer.y})
                        : body.yaw;
  scene::place(registry.get<Transform>(partner.entity), place, yaw);
  partner.follow.place(originalPointOf(place), assets::yawToOriginal(yaw));
  partner.follow.trail().forget(originalPointOf(body.position));
  partner.motion = Motion::Idle;
  registry.get<AnimationIntent>(partner.entity) = {};
}

void moveGuestPartners(Field& field, std::int32_t frames) {
  const FieldBodies& bodies = field.bodies();
  entt::registry& registry = bodies.world->registry();
  for (GuestPlayer& player : field.actors().guests().players()) {
    if (!player.partner || player.drivenPartner) {
      continue;
    }
    GuestPartner& partner = *player.partner;
    for (std::int32_t frame = 0; frame < frames; ++frame) {
      const glm::vec3 playerPosition = registry.get<Transform>(player.entity).position;
      Transform& transform = registry.get<Transform>(partner.entity);
      if (groundDistance(transform.position, playerPosition) >
          bodies.rules.partner.teleportDistance) {
        placeGuestPartner(field, player, partner);
        continue;
      }
      const float height = transform.position.y;
      partner.follow.tick(withFixedRandom(followFrame(field, playerPosition, height, partner.radius)));
      transform.position = worldPointOf(partner.follow.position(), height);
      transform.yaw = std::remainder(assets::yawFromOriginal(partner.follow.rotation()), Turn);
      partner.motion = motionOfClip(partner.follow.clip().id);
    }
    registry.get<AnimationIntent>(partner.entity) = {.motion = partner.motion, .speedScale = 1.0F};
  }
}

void tickGuests(Field& field, float seconds) {
  for (GuestPlayer& player : field.actors().guests().players()) {
    moveGuest(field, player, seconds);
  }
}

void resetGuestMotion(Field& field, bool clearInput) {
  const FieldBodies& bodies = field.bodies();
  entt::registry& registry = bodies.world->registry();
  for (GuestPlayer& player : field.actors().guests().players()) {
    restartGuest(player, registry, bodies.rules.transition.frameSeconds);
    if (clearInput) {
      player.input = {};
      player.walk.target().clear();
    }
    if (player.partner) {
      player.partner->motion = Motion::Idle;
      registry.get<AnimationIntent>(player.partner->entity) = {};
    }
  }
}

void placeGuestsNearHost(Field& field) {
  auto& players = field.actors().guests().players();
  if (players.empty()) {
    return;
  }
  const FieldBodies& bodies = field.bodies();
  entt::registry& registry = bodies.world->registry();
  const glm::vec3 host = registry.get<Transform>(bodies.player).position;
  for (GuestPlayer& player : players) {
    const std::optional<glm::vec3> place = freeSpotNearHost(field, player.id);
    if (place) {
      const glm::vec2 towardHost = ground(host) - ground(*place);
      scene::place(registry.get<Transform>(player.entity), *place,
                   assets::yawOfDirection({towardHost.x, 0.0F, towardHost.y}));
    } else {
      core::logWarning("[field] could not find a free spawn near the host for player {}",
                       player.id);
    }
    restartGuest(player, registry, bodies.rules.transition.frameSeconds);
    player.input = {};
    player.walk.target().clear();
    player.waitingAtWarp = false;
    player.driven.reset();
    player.drivenPartner.reset();
    if (player.partner) {
      placeGuestPartner(field, player, *player.partner);
    }
  }
}

bool spotTaken(const Field& field, glm::vec3 spot, PlayerId self) {
  const FieldBodies& bodies = field.bodies();
  const entt::registry& registry = bodies.world->registry();
  const GroundSquare square{.centre = ground(spot), .half = bodies.rules.player.radius};
  const auto on = [&](scene::Entity entity, float half) {
    return bodiesOverlap(square,
                         {.centre = ground(registry.get<Transform>(entity).position), .half = half});
  };
  if (on(bodies.player, bodies.rules.player.radius) ||
      on(bodies.partner, bodies.rules.partner.mover.radius)) {
    return true;
  }
  if (std::ranges::any_of(field.npcs().roster().bodies(),
                          [&](const NpcBody& npc) { return on(npc.entity, npc.half); })) {
    return true;
  }
  return std::ranges::any_of(field.actors().guests().players(), [&](const GuestPlayer& other) {
    if (other.id == self) {
      return false;
    }
    return on(other.entity, bodies.rules.player.radius) ||
           (other.partner && on(other.partner->entity, other.partner->radius));
  });
}

std::optional<glm::vec3> freeSpotNearHost(const Field& field, PlayerId self) {
  const FieldBodies& bodies = field.bodies();
  const glm::vec3 host = bodies.world->registry().get<Transform>(bodies.player).position;
  constexpr std::array<glm::vec2, 8> Directions{{{1.0F, 0.0F},
                                                 {-1.0F, 0.0F},
                                                 {0.0F, 1.0F},
                                                 {0.0F, -1.0F},
                                                 {1.0F, 1.0F},
                                                 {-1.0F, 1.0F},
                                                 {1.0F, -1.0F},
                                                 {-1.0F, -1.0F}}};
  constexpr std::int32_t SpawnRings = 24;
  const float radius = bodies.rules.player.radius;
  const float spacing = (radius * 2.0F) + 25.0F;
  for (std::int32_t ring = 1; ring <= SpawnRings; ++ring) {
    for (const glm::vec2 direction : Directions) {
      const glm::vec3 candidate =
          host + glm::vec3{direction.x * spacing * static_cast<float>(ring), 0.0F,
                           direction.y * spacing * static_cast<float>(ring)};
      if (fitsOnGrid(field.terrain().collision(), candidate, radius) &&
          !spotTaken(field, candidate, self)) {
        return candidate;
      }
    }
  }
  return std::nullopt;
}

void placeDrivenGuests(Field& field) {
  entt::registry& registry = field.bodies().world->registry();
  for (GuestPlayer& player : field.actors().guests().players()) {
    if (player.drivenPartner && player.partner) {
      GuestPartner& partner = *player.partner;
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
    Transform& transform = registry.get<Transform>(player.entity);
    if (player.drivenPlacements && *player.drivenPlacements != player.driven->placements) {
      scene::place(transform, player.driven->position, player.driven->yaw);
    } else {
      transform.position = player.driven->position;
      transform.yaw = player.driven->yaw;
    }
    player.drivenPlacements = player.driven->placements;
    player.walk.motion() = player.driven->motion;
    registry.get<AnimationIntent>(player.entity) = {.motion = player.driven->motion,
                                                                .speedScale = 1.0F};
  }
}

} // namespace dwe::game::field
