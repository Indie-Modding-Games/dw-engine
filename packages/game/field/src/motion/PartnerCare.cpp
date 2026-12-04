#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/grid.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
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

void Field::holdForCare(bool held, CareClock clock) {
  if (held) {
    careClock_ = clock;
  }
  if (held == careHeld_) {
    return;
  }
  careHeld_ = held;
  careWalk_.reset();
  if (!held && !scriptHeld_) {
    // partner.c: setCameraFollowPlayer.
    scriptCamera_.reset();
    cameraPan_.reset();
  }
  moveTarget_.reset();
  path_.clear();
  partnerStuckSeconds_ = 0.0F;
  entt::registry& registry = world_->registry();
  const Motion partnerMotion = registry.get<AnimationIntent>(partner_).motion;
  registry.get<AnimationIntent>(player_) = {};
  registry.get<AnimationIntent>(partner_) = {};
  core::logDebug("[port:care] tamerSetState({}) (partner.c: the care scenes hold the player)",
                 held ? "6" : "0");
  if (!held) {
    releaseHandoff("care");
    // partner.c: tickPartnerToilet sub state 4 lets the script go with the walk clip still on, and
    // partnerTickWalking (state 1) goes on from it: a partner let go walking walks on, it does not
    // stand first.
    if (!scriptHeld_ && (partnerMotion == Motion::Walk || partnerMotion == Motion::Run)) {
      // On the clip's frame the walk got to: its pass goes on before the follow picks another.
      const auto frame =
          static_cast<std::size_t>(std::lround(careClipSeconds_ / rules_.transition.frameSeconds));
      playPartnerFrom(partnerMotion == Motion::Run ? PartnerRunClip : PartnerWalkClip, frame, {});
    }
  }
}

void Field::walkPartnerToRange(float range) {
  if (!careHeld_) {
    return;
  }
  entt::registry& registry = world_->registry();
  const float distance = groundDistance(registry.get<Transform>(partner_).position,
                                        registry.get<Transform>(player_).position);
  // partner.c: checkEatDistance is close at the range or nearer; close walks away (sub state 1),
  // far walks up (sub state 2).
  careWalk_ = CareWalk{.range = range,
                       .away = distance <= range,
                       .point = std::nullopt,
                       .motion = Motion::Walk,
                       .collides = true};
  partnerStuckSeconds_ = 0.0F;
  core::logDebug("[port:care] partnerTickFeedItem (partner.c:434): distance {:.0f}, range {:.0f}: "
                 "sub state {}",
                 distance, range, careWalk_->away ? 1 : 2);
}

void Field::tickCare(float seconds) {
  // clock.c: tickGameClock runs: the partner states that hold the player keep the game time, but
  // the sleep's (partner.c: partnerTickSleep, stopGameTime).
  gameTimeRan_ = careClock_ == CareClock::Runs;
  entt::registry& registry = world_->registry();
  // tamer.c: tamerTickIdle: the partner's care holds the player (its state 6), who stands with
  // animation 0 until let go.
  registry.get<AnimationIntent>(player_) = {};
  tickCareWalk(seconds);
  tickCameraPan(seconds);
  tickNpcs(seconds, false);
  tickFadeIn(seconds);
}

void Field::holdForItem(ItemHold hold) {
  if (hold == itemHold_) {
    return;
  }
  std::int32_t state = 0;
  if (hold == ItemHold::Ground) {
    state = 7;
  } else if (hold == ItemHold::Chest) {
    state = 14;
  }
  core::logDebug("[port:field_items] tamerSetState({})", state);
  itemHold_ = hold;
  moveTarget_.reset();
  path_.clear();
  partnerStuckSeconds_ = 0.0F;
  entt::registry& registry = world_->registry();
  registry.get<AnimationIntent>(player_) = {};
  if (hold == ItemHold::Chest) {
    registry.get<AnimationIntent>(partner_) = {};
    follow_.standHeld();
  }
}

void Field::tickItemHold(float seconds, bool wasFollowing) {
  // clock.c: tickGameClock runs on: the notice holds the player's state only.
  gameTimeRan_ = true;
  // The notice takes the presses: none walks the player or reaches a cell or an NPC.
  input_ = {};
  entt::registry& registry = world_->registry();
  playerMotion_ = Motion::Idle;
  registry.get<AnimationIntent>(player_) = {};
  if (itemHold_ == ItemHold::Ground) {
    // partner.c: partnerTickNormal goes on while tamerTickPickupItem holds the player: the partner
    // follows and turns to the player as it does while the player stands.
    const std::int32_t frames = takeFrames(seconds);
    if (frames == 0) {
      partnerFollowing_ = wasFollowing;
    }
    movePartnerFrames(frames);
  }
  // overworld.c: NPCEntityTickOverworld walks the NPCs on; their talks and touches wait for the
  // player's state 0.
  tickNpcs(seconds, false);
}

void Field::faceEachOther() {
  entt::registry& registry = world_->registry();
  auto& partner = registry.get<Transform>(partner_);
  auto& player = registry.get<Transform>(player_);
  const glm::vec3 toPlayer = player.position - partner.position;
  if (toPlayer.x != 0.0F || toPlayer.z != 0.0F) {
    // At once (partner.c: entityLookAtLocation): nothing to draw between the old facings.
    partner.yaw = assets::yawOfDirection(toPlayer);
    player.yaw = assets::yawOfDirection(-toPlayer);
    partner.previousYaw = partner.yaw;
    player.previousYaw = player.yaw;
  }
}

void Field::walkPartnerTo(glm::vec3 point, Motion motion) {
  if (!careHeld_) {
    return;
  }
  careWalk_ =
      CareWalk{.range = 0.0F, .away = false, .point = point, .motion = motion, .collides = true};
  partnerStuckSeconds_ = 0.0F;
  // tickEntityWalkTo's caller starts the clip as it sets the walk (startAnimation): the partner
  // walks from this frame, not after a frame of standing. A walk on with the clip a walk just
  // ended on goes on with it (tickPartnerToilet sub states 1 and 2 keep sub state 0's run).
  auto& intent = world_->registry().get<AnimationIntent>(partner_);
  if (intent.motion != motion) {
    careClipSeconds_ = 0.0F;
  }
  intent = {.motion = motion, .speedScale = 1.0F};
}

void Field::runPartnerUp() {
  comePartnerUp(Motion::Run, true);
}

void Field::walkPartnerUp() {
  comePartnerUp(Motion::Walk, false);
}

void Field::comePartnerUp(Motion motion, bool collides) {
  if (!careHeld_) {
    return;
  }
  const PartnerRules& rules = rules_.partner;
  careWalk_ = CareWalk{.range = rules.runDistance * rules.mover.radius,
                       .away = false,
                       .point = std::nullopt,
                       .motion = motion,
                       .collides = collides};
  partnerStuckSeconds_ = 0.0F;
}

void Field::tickCareWalk(float seconds) {
  if (!careWalk_) {
    return;
  }
  entt::registry& registry = world_->registry();
  const auto& transform = registry.get<Transform>(partner_);
  const glm::vec3 playerPosition = registry.get<Transform>(player_).position;
  const bool toPoint = careWalk_->point.has_value();
  const glm::vec3 target = careWalk_->point.value_or(playerPosition);
  const float distance = groundDistance(transform.position, target);
  bool there = false;
  if (toPoint) {
    // tickEntityWalkTo: there once on the point's cell (getModelTile).
    there = distance <= CareArrival ||
            assets::originalCellAt(transform.position) == assets::originalCellAt(target);
  } else {
    there = careWalk_->away ? distance > careWalk_->range : distance <= careWalk_->range;
  }
  // The original walks on into a wall; the engine gives up once stuck, where it stands.
  if (there || partnerStuckSeconds_ > rules_.partner.stuckSeconds) {
    if (!there) {
      core::logDebug("[port:care] the partner is stuck {:.0f} short of its care walk's end: it "
                     "stops there",
                     toPoint ? distance : std::abs(distance - careWalk_->range));
    }
    // tickEntityWalkTo ends on the point with the walk clip still on (tickPartnerToilet sub
    // states 1, 2 and 4): the next step starts its own clip.
    if (toPoint && there) {
      registry.get<AnimationIntent>(partner_) = {.motion = careWalk_->motion, .speedScale = 1.0F};
    }
    careWalk_.reset();
    partnerStuckSeconds_ = 0.0F;
    if (!toPoint) {
      faceEachOther();
    }
    return;
  }
  const glm::vec2 toTarget = ground(target) - ground(transform.position);
  glm::vec2 heading = ground(assets::forwardOfYaw(transform.yaw));
  if (glm::length(toTarget) > 0.0F) {
    heading = glm::normalize(toTarget) * (careWalk_->away ? -1.0F : 1.0F);
  }
  // A walk to a point stops on it (tickEntityWalkTo); one to a range walks on until it crosses it.
  stepCareWalk(heading, toPoint ? distance : std::numeric_limits<float>::max(), careWalk_->motion,
               seconds, !toPoint && careWalk_->collides);
  careClipSeconds_ += seconds;
}

void Field::stepCareWalk(glm::vec2 heading, float distance, Motion motion, float seconds,
                         bool collides) {
  entt::registry& registry = world_->registry();
  auto& transform = registry.get<Transform>(partner_);
  const PartnerRules& rules = rules_.partner;
  const float expected =
      (motion == Motion::Run ? rules.mover.runSpeed : rules.mover.walkSpeed) * seconds;
  const glm::vec2 step = heading * std::min(expected, distance);
  glm::vec3 reached = transform.position + glm::vec3{step.x, 0.0F, step.y};
  if (collides) {
    const GridMove move = moveOnGrid(collision_, transform.position, step, rules.mover.radius);
    reached = npcs_.blocks(transform.position, move.position, rules.mover.radius)
                  ? transform.position
                  : move.position;
  }
  const float moved = groundDistance(reached, transform.position);
  transform.position = reached;
  transform.yaw = assets::yawOfDirection({heading.x, 0.0F, heading.y});
  registry.get<AnimationIntent>(partner_) = {
      .motion = motion,
      .speedScale = expected > 0.0F ? std::clamp(moved / expected, 0.0F, 1.0F) : 1.0F};
  const float wanted = std::min(expected, distance);
  partnerStuckSeconds_ = moved < wanted * StuckFraction ? partnerStuckSeconds_ + seconds : 0.0F;
  // partner.c: entityLookAtLocation: the player looks at the partner meanwhile.
  auto& player = registry.get<Transform>(player_);
  const glm::vec3 toPartner = transform.position - player.position;
  if (toPartner.x != 0.0F || toPartner.z != 0.0F) {
    player.yaw = assets::yawOfDirection(toPartner);
  }
}

} // namespace dwe::game::field
