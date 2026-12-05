#include <CareWalks.hpp>
#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldGrid.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

// A care walk to a point is there this close to it (partner.c: tickEntityWalkTo ends on it).
constexpr float CareArrival = 1.0F;

} // namespace

void CareWalks::walkToRange(float range) {
  if (!field_->stage().holds().heldForCare()) {
    return;
  }
  entt::registry& registry = bodies_->world->registry();
  const float distance = groundDistance(registry.get<Transform>(bodies_->partner).position,
                                        registry.get<Transform>(bodies_->player).position);
  // partner.c: checkEatDistance is close at the range or nearer; close walks away (sub state 1),
  // far walks up (sub state 2).
  walk_ = Walk{.range = range,
               .away = distance <= range,
               .point = std::nullopt,
               .motion = Motion::Walk,
               .collides = true};
  field_->actors().partner().placement().stuckSeconds() = 0.0F;
  core::logDebug("[port:care] partnerTickFeedItem (partner.c:434): distance {:.0f}, range {:.0f}: "
                 "sub state {}",
                 distance, range, walk_->away ? 1 : 2);
}

void CareWalks::walkTo(glm::vec3 point, Motion motion) {
  if (!field_->stage().holds().heldForCare()) {
    return;
  }
  walk_ = Walk{.range = 0.0F, .away = false, .point = point, .motion = motion, .collides = true};
  field_->actors().partner().placement().stuckSeconds() = 0.0F;
  // tickEntityWalkTo's caller starts the clip as it sets the walk (startAnimation): the partner
  // walks from this frame, not after a frame of standing. A walk on with the clip a walk just
  // ended on goes on with it (tickPartnerToilet sub states 1 and 2 keep sub state 0's run).
  auto& intent = bodies_->world->registry().get<AnimationIntent>(bodies_->partner);
  if (intent.motion != motion) {
    clipSeconds_ = 0.0F;
  }
  intent = {.motion = motion, .speedScale = 1.0F};
}

void CareWalks::runUp() {
  comeUp(Motion::Run, true);
}

void CareWalks::walkUp() {
  comeUp(Motion::Walk, false);
}

void CareWalks::comeUp(Motion motion, bool collides) {
  if (!field_->stage().holds().heldForCare()) {
    return;
  }
  const PartnerRules& rules = bodies_->rules.partner;
  walk_ = Walk{.range = rules.runDistance * rules.mover.radius,
               .away = false,
               .point = std::nullopt,
               .motion = motion,
               .collides = collides};
  field_->actors().partner().placement().stuckSeconds() = 0.0F;
}

void CareWalks::tick(float seconds) {
  if (!walk_) {
    return;
  }
  entt::registry& registry = bodies_->world->registry();
  const auto& transform = registry.get<Transform>(bodies_->partner);
  const glm::vec3 playerPosition = registry.get<Transform>(bodies_->player).position;
  const bool toPoint = walk_->point.has_value();
  const glm::vec3 target = walk_->point.value_or(playerPosition);
  const float distance = groundDistance(transform.position, target);
  bool there = false;
  if (toPoint) {
    // tickEntityWalkTo: there once on the point's cell (getModelTile).
    there = distance <= CareArrival ||
            assets::originalCellAt(transform.position) == assets::originalCellAt(target);
  } else {
    there = walk_->away ? distance > walk_->range : distance <= walk_->range;
  }
  // The original walks on into a wall; the engine gives up once stuck, where it stands.
  if (there ||
      field_->actors().partner().placement().stuckSeconds() > bodies_->rules.partner.stuckSeconds) {
    if (!there) {
      core::logDebug("[port:care] the partner is stuck {:.0f} short of its care walk's end: it "
                     "stops there",
                     toPoint ? distance : std::abs(distance - walk_->range));
    }
    // tickEntityWalkTo ends on the point with the walk clip still on (tickPartnerToilet sub
    // states 1, 2 and 4): the next step starts its own clip.
    if (toPoint && there) {
      registry.get<AnimationIntent>(bodies_->partner) = {.motion = walk_->motion,
                                                         .speedScale = 1.0F};
    }
    walk_.reset();
    field_->actors().partner().placement().stuckSeconds() = 0.0F;
    if (!toPoint) {
      field_->actors().faceEachOther();
    }
    return;
  }
  const glm::vec2 toTarget = ground(target) - ground(transform.position);
  glm::vec2 heading = ground(assets::forwardOfYaw(transform.yaw));
  if (glm::length(toTarget) > 0.0F) {
    heading = glm::normalize(toTarget) * (walk_->away ? -1.0F : 1.0F);
  }
  // A walk to a point stops on it (tickEntityWalkTo); one to a range walks on until it crosses it.
  step(heading, toPoint ? distance : std::numeric_limits<float>::max(), walk_->motion, seconds,
       !toPoint && walk_->collides);
  clipSeconds_ += seconds;
}

void CareWalks::step(glm::vec2 heading, float distance, Motion motion, float seconds,
                     bool collides) {
  entt::registry& registry = bodies_->world->registry();
  auto& transform = registry.get<Transform>(bodies_->partner);
  const PartnerRules& rules = bodies_->rules.partner;
  const float expected =
      (motion == Motion::Run ? rules.mover.runSpeed : rules.mover.walkSpeed) * seconds;
  const glm::vec2 step = heading * std::min(expected, distance);
  glm::vec3 reached = transform.position + glm::vec3{step.x, 0.0F, step.y};
  if (collides) {
    const GridMove move =
        moveOnGrid(field_->terrain().collision(), transform.position, step, rules.mover.radius);
    reached = field_->npcs().walk().blocks(transform.position, move.position, rules.mover.radius)
                  ? transform.position
                  : move.position;
  }
  const float moved = groundDistance(reached, transform.position);
  transform.position = reached;
  transform.yaw = assets::yawOfDirection({heading.x, 0.0F, heading.y});
  registry.get<AnimationIntent>(bodies_->partner) = {
      .motion = motion,
      .speedScale = expected > 0.0F ? std::clamp(moved / expected, 0.0F, 1.0F) : 1.0F};
  const float wanted = std::min(expected, distance);
  field_->actors().partner().placement().stuckSeconds() =
      moved < wanted * StuckFraction
          ? field_->actors().partner().placement().stuckSeconds() + seconds
          : 0.0F;
  // partner.c: entityLookAtLocation: the player looks at the partner meanwhile.
  auto& player = registry.get<Transform>(bodies_->player);
  const glm::vec3 toPartner = transform.position - player.position;
  if (toPartner.x != 0.0F || toPartner.z != 0.0F) {
    player.yaw = assets::yawOfDirection(toPartner);
  }
}

} // namespace dwe::game::field
