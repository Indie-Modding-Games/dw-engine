#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/grid.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>

#include "motion/GroundMath.hpp"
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

} // namespace

void Field::placeOtherPartner(const PlayerRuntime& player, OtherPartner& partner) {
  // Next to its player, on the first free side, as a map entry puts the host's partner; on the
  // player when no side fits.
  const Transform& body = world_->registry().get<Transform>(player.fieldPlayer.entity);
  const float spacing = rules_.player.radius + partner.radius + 25.0F;
  const glm::vec3 behind = -assets::forwardOfYaw(body.yaw);
  constexpr std::array<float, 8> Turns{0.0F, 0.25F, -0.25F, 0.5F, 0.125F, -0.125F, 0.375F, -0.375F};
  glm::vec3 place = body.position;
  for (const float turn : Turns) {
    const float angle = turn * Turn;
    const glm::vec3 direction{(behind.x * std::cos(angle)) - (behind.z * std::sin(angle)), 0.0F,
                              (behind.x * std::sin(angle)) + (behind.z * std::cos(angle))};
    const glm::vec3 candidate = body.position + (direction * spacing);
    if (fitsOnGrid(collision_, candidate, partner.radius)) {
      place = candidate;
      break;
    }
  }
  const glm::vec2 towardPlayer = ground(body.position) - ground(place);
  const float yaw = glm::length(towardPlayer) > 0.0F
                        ? assets::yawOfDirection({towardPlayer.x, 0.0F, towardPlayer.y})
                        : body.yaw;
  scene::place(world_->registry().get<Transform>(partner.entity), place, yaw);
  partner.follow.place(originalPointOf(place), assets::yawToOriginal(yaw));
  partner.follow.forgetTrail(originalPointOf(body.position));
  partner.motion = Motion::Idle;
  world_->registry().get<AnimationIntent>(partner.entity) = {};
}

void Field::moveOtherPartners(std::int32_t frames) {
  entt::registry& registry = world_->registry();
  for (PlayerRuntime& player : otherPlayers_) {
    if (!player.partner || player.drivenPartner) {
      continue;
    }
    OtherPartner& partner = *player.partner;
    for (std::int32_t frame = 0; frame < frames; ++frame) {
      const glm::vec3 playerPosition = registry.get<Transform>(player.fieldPlayer.entity).position;
      Transform& transform = registry.get<Transform>(partner.entity);
      if (groundDistance(transform.position, playerPosition) > rules_.partner.teleportDistance) {
        placeOtherPartner(player, partner);
        continue;
      }
      const float height = transform.position.y;
      partner.follow.tick(withFixedRandom(followFrame(playerPosition, height, partner.radius)));
      transform.position = worldPointOf(partner.follow.position(), height);
      transform.yaw = std::remainder(assets::yawFromOriginal(partner.follow.rotation()), Turn);
      partner.motion = motionOfClip(partner.follow.clip().id);
    }
    registry.get<AnimationIntent>(partner.entity) = {.motion = partner.motion, .speedScale = 1.0F};
  }
}

void Field::tickOtherPlayers(float seconds) {
  for (PlayerRuntime& player : otherPlayers_) {
    moveOtherPlayer(player, seconds);
  }
}

void Field::resetOtherPlayerMotion(bool clearInput) {
  for (PlayerRuntime& player : otherPlayers_) {
    player.motion = Motion::Idle;
    player.pressed = false;
    player.frameClock = rules_.transition.frameSeconds;
    if (clearInput) {
      player.fieldPlayer.input = {};
      player.fieldPlayer.moveTarget.reset();
      player.fieldPlayer.path.clear();
      player.fieldPlayer.pathStallSeconds = 0.0F;
    }
    world_->registry().get<AnimationIntent>(player.fieldPlayer.entity) = {};
    if (player.partner) {
      player.partner->motion = Motion::Idle;
      world_->registry().get<AnimationIntent>(player.partner->entity) = {};
    }
  }
}

void Field::placeOtherPlayersNearHost() {
  if (otherPlayers_.empty()) {
    return;
  }
  const glm::vec3 host = world_->registry().get<Transform>(player_).position;
  for (PlayerRuntime& player : otherPlayers_) {
    const std::optional<glm::vec3> place = freeSpotNearHost(player.fieldPlayer.id);
    if (place) {
      const glm::vec2 towardHost = ground(host) - ground(*place);
      scene::place(world_->registry().get<Transform>(player.fieldPlayer.entity), *place,
                   assets::yawOfDirection({towardHost.x, 0.0F, towardHost.y}));
    } else {
      core::logWarning("[field] could not find a free spawn near the host for player {}",
                       player.fieldPlayer.id);
    }
    player.motion = Motion::Idle;
    player.pressed = false;
    player.frameClock = rules_.transition.frameSeconds;
    player.fieldPlayer.input = {};
    player.fieldPlayer.moveTarget.reset();
    player.fieldPlayer.path.clear();
    player.fieldPlayer.waitingAtWarp = false;
    player.driven.reset();
    player.drivenPartner.reset();
    world_->registry().get<AnimationIntent>(player.fieldPlayer.entity) = {};
    if (player.partner) {
      placeOtherPartner(player, *player.partner);
    }
  }
}

bool Field::spotTaken(glm::vec3 spot, PlayerId self) const {
  const entt::registry& registry = world_->registry();
  const GroundSquare square{.centre = ground(spot), .half = rules_.player.radius};
  const auto on = [&](scene::Entity entity, float half) {
    return overlaps(square,
                    {.centre = ground(registry.get<Transform>(entity).position), .half = half});
  };
  if (on(player_, rules_.player.radius) || on(partner_, rules_.partner.mover.radius)) {
    return true;
  }
  if (std::ranges::any_of(npcs_.bodies(),
                          [&](const NpcBody& npc) { return on(npc.entity, npc.half); })) {
    return true;
  }
  return std::ranges::any_of(otherPlayers_, [&](const PlayerRuntime& other) {
    if (other.fieldPlayer.id == self) {
      return false;
    }
    return on(other.fieldPlayer.entity, rules_.player.radius) ||
           (other.partner && on(other.partner->entity, other.partner->radius));
  });
}

std::optional<glm::vec3> Field::freeSpotNearHost(PlayerId self) const {
  const glm::vec3 host = world_->registry().get<Transform>(player_).position;
  constexpr std::array<glm::vec2, 8> Directions{{{1.0F, 0.0F},
                                                 {-1.0F, 0.0F},
                                                 {0.0F, 1.0F},
                                                 {0.0F, -1.0F},
                                                 {1.0F, 1.0F},
                                                 {-1.0F, 1.0F},
                                                 {1.0F, -1.0F},
                                                 {-1.0F, -1.0F}}};
  constexpr std::int32_t SpawnRings = 24;
  const float spacing = (rules_.player.radius * 2.0F) + 25.0F;
  for (std::int32_t ring = 1; ring <= SpawnRings; ++ring) {
    for (const glm::vec2 direction : Directions) {
      const glm::vec3 candidate =
          host + glm::vec3{direction.x * spacing * static_cast<float>(ring), 0.0F,
                           direction.y * spacing * static_cast<float>(ring)};
      if (fitsOnGrid(collision_, candidate, rules_.player.radius) && !spotTaken(candidate, self)) {
        return candidate;
      }
    }
  }
  return std::nullopt;
}

void Field::moveOtherPlayer(PlayerRuntime& player, float seconds) {
  constexpr float Slack = 1e-4F;
  constexpr std::int32_t MaxFrames = 8;
  if (player.driven) {
    return;
  }
  Transform& transform = world_->registry().get<Transform>(player.fieldPlayer.entity);
  if (!player.fieldPlayer.waitingAtWarp &&
      warpsOn(collision_.trigger(assets::originalCellAt(transform.position)).value_or(0))) {
    player.fieldPlayer.waitingAtWarp = true;
  }
  if (player.fieldPlayer.waitingAtWarp) {
    player.fieldPlayer.input = {};
    player.fieldPlayer.moveTarget.reset();
    player.fieldPlayer.path.clear();
    player.motion = Motion::Idle;
    world_->registry().get<AnimationIntent>(player.fieldPlayer.entity) = {};
    return;
  }
  const float frame = rules_.transition.frameSeconds;
  const FieldInput& input = player.fieldPlayer.input;
  const float length = glm::length(input.stick);
  const bool wants = length > rules_.input.deadZone || player.fieldPlayer.moveTarget.has_value();
  if (wants && !player.pressed && player.motion == Motion::Idle) {
    player.frameClock = std::max(player.frameClock, frame);
  }
  player.pressed = wants;
  std::int32_t frames = 0;
  while (player.frameClock + Slack >= frame && frames < MaxFrames) {
    player.frameClock = std::max(0.0F, player.frameClock - frame);
    ++frames;
  }
  if (frames == MaxFrames) {
    player.frameClock = 0.0F;
  }
  player.frameClock += seconds;

  Step step;
  if (length > rules_.input.deadZone) {
    const glm::vec3 right{-cameraForward_.z, 0.0F, cameraForward_.x};
    const glm::vec3 direction = (right * input.stick.x) + (cameraForward_ * input.stick.y);
    step = {.direction = glm::normalize(ground(direction)), .run = input.run};
  } else if (player.fieldPlayer.moveTarget) {
    step = {.run = input.run, .followPath = true};
  }
  if (frames > 0) {
    for (std::int32_t i = 0; i < frames; ++i) {
      stepOtherPlayer(player, step);
    }
  }
  world_->registry().get<AnimationIntent>(player.fieldPlayer.entity) = {.motion = player.motion,
                                                                        .speedScale = 1.0F};
}

void Field::stepOtherPlayer(PlayerRuntime& player, const Step& step) {
  const scene::Entity entity = player.fieldPlayer.entity;
  Transform& transform = world_->registry().get<Transform>(entity);
  const Motion wanted = (step.direction == glm::vec2{0.0F} && !step.followPath)
                            ? Motion::Idle
                            : (step.run ? Motion::Run : Motion::Walk);
  const bool starts = wanted != player.motion;
  player.motion = wanted;
  if (wanted == Motion::Idle) {
    return;
  }
  const float frame = rules_.transition.frameSeconds;
  const float distance =
      (wanted == Motion::Run ? rules_.player.runSpeed : rules_.player.walkSpeed) * frame;
  if (step.followPath) {
    if (starts) {
      return;
    }
    const glm::vec3 start = transform.position;
    const glm::vec2 facing = followPath(player.fieldPlayer.moveTarget, player.fieldPlayer.path,
                                        transform.position, distance);
    if (facing == glm::vec2{0.0F}) {
      player.motion = Motion::Idle;
      return;
    }
    const glm::vec2 moved = ground(transform.position - start);
    if (npcs_.blocks(start, transform.position, rules_.player.radius) ||
        touchesOwnPartner(player, start, moved)) {
      transform.position = start;
    }
    transform.yaw = turnToward(transform.yaw, assets::yawOfDirection({facing.x, 0.0F, facing.y}),
                               rules_.player.turnSpeed * frame);
    if (!player.fieldPlayer.moveTarget) {
      return;
    }
    const float advanced = groundDistance(transform.position, start);
    player.fieldPlayer.pathStallSeconds =
        advanced < distance * StuckFraction ? player.fieldPlayer.pathStallSeconds + frame : 0.0F;
    if (player.fieldPlayer.pathStallSeconds > PathStallSeconds) {
      player.fieldPlayer.pathStallSeconds = 0.0F;
      if (!player.fieldPlayer.path.empty()) {
        player.fieldPlayer.path.erase(player.fieldPlayer.path.begin());
      }
      if (player.fieldPlayer.path.empty()) {
        player.fieldPlayer.moveTarget.reset();
      }
    }
    return;
  }
  transform.yaw =
      turnToward(transform.yaw, assets::yawOfDirection({step.direction.x, 0.0F, step.direction.y}),
                 rules_.player.turnSpeed * frame);
  if (starts) {
    return;
  }
  const glm::vec3 start = transform.position;
  const glm::vec2 movement = still(ground(assets::forwardOfYaw(transform.yaw)) * distance);
  const glm::vec3 end = start + glm::vec3{movement.x, 0.0F, movement.y};
  const bool touchesActor = touchesOwnPartner(player, start, movement);
  if (!stepCollides(collision_, start, movement, rules_.player.radius)) {
    if (!touchesActor && !npcs_.blocks(start, end, rules_.player.radius)) {
      transform.position = end;
    }
    return;
  }
  const Grace grace = collisionGrace(transform.yaw, distance, [&](glm::vec2 probe) {
    const glm::vec3 probeEnd = start + glm::vec3{probe.x, 0.0F, probe.y};
    return stepCollides(collision_, start, probe, rules_.player.radius) ||
           touchesOwnPartner(player, start, probe) ||
           npcs_.blocks(start, probeEnd, rules_.player.radius);
  });
  transform.yaw = grace.yaw;
  transform.position += glm::vec3{grace.step.x, 0.0F, grace.step.y};
}

bool Field::touchesOwnPartner(const PlayerRuntime& player, glm::vec3 from, glm::vec2 step) const {
  if (!player.fieldPlayer.partner) {
    return false;
  }
  const GroundSquare moved{.centre = ground(from) + step, .half = rules_.player.radius};
  const GroundSquare partner{
      .centre = ground(world_->registry().get<Transform>(*player.fieldPlayer.partner).position),
      .half = rules_.partner.mover.radius};
  return overlaps(moved, partner);
}

} // namespace dwe::game::field
