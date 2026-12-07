#include <Field.hpp>
#include <FieldPartner.hpp>

#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

#include "motion/FollowFrame.hpp"
#include "motion/GroundMath.hpp"
#include "motion/PartnerClips.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

PartnerFollow followOf(const FieldRules& rules) {
  PartnerFollow follow(static_cast<std::int32_t>(std::lround(rules.partner.mover.radius)),
                       defaultPartnerClips(rules.partner.mover, rules.transition.frameSeconds));
  follow.setGestureWait(rules.partner.gestureIdlePlays);
  return follow;
}

void stepPartner(Field& field, FieldPartner& partner, float seconds) {
  const FieldBodies& bodies = field.bodies();
  entt::registry& registry = bodies.world->registry();
  const glm::vec3 playerPosition = registry.get<Transform>(bodies.player).position;
  const PartnerRules& rules = bodies.rules.partner;
  PartnerPlacement& placement = partner.placement();
  const auto& offScreen = partner.cues().offScreen();
  partner.following() = false;
  // The engine's rescue of a partner left far behind (a sulking partner walks while the player
  // runs, partner.c: partnerTickWalking): it comes back from just off the screen's edge, so it is
  // never seen to jump (the original brings it there from off screen, map.c:
  // tickPartnerWaypoints).
  auto& transform = registry.get<Transform>(bodies.partner);
  if (groundDistance(transform.position, playerPosition) > rules.teleportDistance) {
    if (!offScreen) {
      placement.placeNearPlayer();
      return;
    }
    // One still in view walks on, as in the original.
    if (offScreen(transform.position) && placement.placeOffScreen()) {
      return;
    }
  }
  if (placement.makesRoom() && placement.makeRoom(seconds)) {
    return;
  }
  partner.body().sync(transform);
  PartnerFollow& follow = partner.follow();
  const OriginalPoint before = follow.position();
  PartnerFollow::Frame frame =
      followFrame(field, playerPosition, transform.position.y, rules.mover.radius);
  frame.mood = partner.cues().mood();
  follow.tick(frame);
  partner.body().show(transform);
  partner.following() = true;
  const Motion motion = motionOfClip(follow.clip().id);
  registry.get<AnimationIntent>(bodies.partner) = {.motion = motion, .speedScale = 1.0F};
  // A walk that goes nowhere for a while (against a wall or turning aside on the spot) is taken
  // next to the player.
  const bool stuck = motion != Motion::Idle && follow.position() == before;
  float& stuckSeconds = placement.stuckSeconds();
  stuckSeconds = stuck ? stuckSeconds + seconds : 0.0F;
  if (stuckSeconds > rules.stuckSeconds) {
    placement.placeNearPlayer();
  }
}

} // namespace

PartnerFollow::Frame followFrame(const Field& field, glm::vec3 playerPosition, float height,
                                 float radius) {
  return {.map = &field.terrain().collision(),
          .player = originalPointOf(playerPosition),
          .playerRadius = static_cast<std::int32_t>(std::lround(field.rules().player.radius)),
          .npcBlocks =
              [&field, height, radius](OriginalPoint from, OriginalPoint to) {
                return field.npcs().walk().blocks(worldPointOf(from, height),
                                                  worldPointOf(to, height), radius);
              },
          .mood = {},
          .randomBelow = field.actors().partner().cues().randomBelow()};
}

void FollowBody::sync(const Transform& transform) {
  if (pose_ && pose_->position == transform.position && pose_->yaw == transform.yaw) {
    return;
  }
  follow_.place(originalPointOf(transform.position), assets::yawToOriginal(transform.yaw));
  pose_ = scene::Pose{.position = transform.position, .yaw = transform.yaw};
}

void FollowBody::show(Transform& transform) {
  transform.position = worldPointOf(follow_.position(), transform.position.y);
  transform.yaw = std::remainder(assets::yawFromOriginal(follow_.rotation()), Turn);
  pose_ = scene::Pose{.position = transform.position, .yaw = transform.yaw};
}

FieldPartner::FieldPartner(Field& field, const FieldBodies& bodies)
    : field_(&field), bodies_(&bodies), body_(followOf(bodies.rules)), placement_(field, bodies) {
  entt::registry& registry = bodies.world->registry();
  registry.emplace<Transform>(bodies.partner);
  registry.emplace<scene::ModelRef>(bodies.partner, bodies.rules.partner.mover.model);
  registry.emplace<AnimationIntent>(bodies.partner);
  registry.emplace<scene::PartnerTag>(bodies.partner, HostPlayerId);
}

CharacterState FieldPartner::state() const {
  return characterStateOf(bodies_->world->registry(), bodies_->partner);
}

void FieldPartner::setClips(assets::ClipMotions clips) {
  const MoverRules& mover = bodies_->rules.partner.mover;
  const float frameSeconds = bodies_->rules.transition.frameSeconds;
  // A script's clip carries the partner by the same root motion (moveByClip).
  if (!clips.empty()) {
    clips = withPartnerWalkSteps(std::move(clips), mover, frameSeconds);
    bodies_->world->registry().emplace_or_replace<CharacterClipMotions>(
        bodies_->partner, std::make_shared<const assets::ClipMotions>(clips));
  }
  follow().setClips(clips.empty() ? defaultPartnerClips(mover, frameSeconds) : std::move(clips));
}

std::optional<PartnerClip> FieldPartner::followClip() const {
  if (!following_ && !field_->stage().holds().heldByScript()) {
    return std::nullopt;
  }
  return follow().clip();
}

void FieldPartner::playFrom(std::int32_t clip, std::size_t frame, OriginalPoint fraction) {
  entt::registry& registry = bodies_->world->registry();
  body_.sync(registry.get<Transform>(bodies_->partner));
  follow().playFrom(clip, frame, fraction);
  following_ = true;
  auto& intent = registry.get<AnimationIntent>(bodies_->partner);
  intent = {.motion = motionOfClip(clip), .speedScale = 1.0F};
  body_.intent() = intent;
}

void FieldPartner::moveFrames(std::int32_t frames) {
  auto& animation = bodies_->world->registry().get<AnimationIntent>(bodies_->partner);
  if (frames == 0) {
    animation = body_.intent();
    return;
  }
  FieldTiming& timing = field_->actors().timing();
  timing.startGlide(bodies_->partner);
  for (std::int32_t frame = 0; frame < frames; ++frame) {
    stepPartner(*field_, *this, bodies_->rules.transition.frameSeconds);
  }
  timing.endGlide(bodies_->partner);
  body_.intent() = animation;
}

} // namespace dwe::game::field
