#include "mechanics/movement/movement.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "core/BattleNumbers.hpp"
#include "mechanics/actions/actions.hpp"
#include "mechanics/animation/animation.hpp"
#include "mechanics/effects/effect_math.hpp"
#include "mechanics/movement/Facings.hpp"
#include "mechanics/movement/StepBlocking.hpp"

namespace dwe::game::battle {

namespace {

// The largest turn of a confused fighter, in the original's angle units (4096 a turn): rand(0x400)
// - 0x200.
constexpr std::int32_t ConfusedTurnSpan = 0x400;

} // namespace

std::int64_t contactRangeSquared(const BattleContext& context, FighterId a, FighterId b) {
  const std::int64_t reach = static_cast<std::int64_t>(context.fighter(a).combatant.radius) +
                             context.fighter(b).combatant.radius;
  return reach * reach;
}

void walkToward(BattleContext& context, FighterId id, Point point) {
  Fighter& fighter = context.fighter(id);
  fighter.collidedWhileBacking = false;
  const Facing original = fighter.facing;
  lookAt(fighter, point);
  if (checkStep(context, id, fighter.facing) != Blocker::None) {
    fighter.facing = original;
    collisionGrace(context, id);
  }
  const auto distance = integerSqrt(distanceSquared(fighter.position, point));
  moveAlongFacing(
      context, id,
      static_cast<std::int32_t>(std::min<std::int64_t>(context.rules->timing.walkSpeed, distance)),
      true);
}

void approach(BattleContext& context, FighterId id, FighterId target) {
  Fighter& fighter = context.fighter(id);
  fighter.collidedWhileBacking = false;
  const Point point = context.fighter(target).position;
  const Facing original = fighter.facing;
  lookAt(fighter, point);
  const auto distance = integerSqrt(distanceSquared(fighter.position, point));
  moveAlongFacing(
      context, id,
      static_cast<std::int32_t>(std::min<std::int64_t>(context.rules->timing.walkSpeed, distance)),
      false);
  // The step still goes (the test does not hold it), but a blocked fighter keeps the facing it had;
  // the grace turn that follows (BTL_tickQueuedMove) leaves the target out, so only something else
  // in the way turns it.
  if (checkStep(context, id, fighter.facing) != Blocker::None) {
    fighter.facing = original;
    collisionGrace(context, id, target);
  }
}

void backAwayFrom(BattleContext& context, FighterId id, FighterId target) {
  Fighter& fighter = context.fighter(id);
  const Fighter& other = context.fighter(target);
  const std::int32_t original = angleOf(fighter.facing);
  lookAt(fighter, other.position);
  const std::int32_t away = wrapAngle(angleOf(fighter.facing) + HalfTurn);
  turnAway(context, id, original, away, angleOf(other.facing));
  moveAlongFacing(context, id, context.rules->timing.walkSpeed, true);
}

void keepDistance(BattleContext& context, FighterId id, FighterId target) {
  Fighter& fighter = context.fighter(id);
  const Fighter& other = context.fighter(target);
  const std::int64_t reach = static_cast<std::int64_t>(fighter.combatant.radius) +
                             other.combatant.radius + context.rules->spacing.contactMargin;
  const std::int64_t contact = reach * reach;
  const DistanceBand& band =
      isWalking(fighter) ? context.rules->spacing.walking : context.rules->spacing.standing;
  const std::int64_t distance = distanceSquared(fighter.position, other.position);
  if (distance < contact + band.nearSquared) {
    backAwayFrom(context, id, target);
  } else if (distance > contact + band.farSquared) {
    walkToward(context, id, other.position);
  } else {
    standIdle(fighter);
    lookAt(fighter, other.position);
  }
}

void turnAtRandom(BattleContext& context, Fighter& fighter) {
  const PartnerAiRules& rules = context.rules->partnerAi;
  if (context.random->below(rules.confusedTurnRoll) < rules.confusedTurnFrom) {
    return;
  }
  const std::int32_t units = context.random->below(ConfusedTurnSpan) - (ConfusedTurnSpan / 2);
  const double angle = Tau * units / AngleUnitsPerTurn;
  const double sine = sineOf(angle);
  const double cosine = cosineOf(angle);
  const double x = fighter.facing.x;
  const double z = fighter.facing.z;
  fighter.facing = {.x = static_cast<std::int32_t>((x * cosine) - (z * sine)),
                    .z = static_cast<std::int32_t>((x * sine) + (z * cosine))};
}

void walkForward(BattleContext& context, FighterId id) {
  moveAlongFacing(context, id, context.rules->timing.walkSpeed, true);
}

bool isWalking(const Fighter& fighter) {
  return fighter.pose == Pose::Walking;
}

void tickRootMotion(BattleContext& context) {
  for (Fighter& fighter : context.state->fighters) {
    if (!fighter.clips || fighter.shown.frozen) {
      continue;
    }
    const auto clip = fighter.clips->find(fighter.shown.clip);
    if (clip == fighter.clips->end() || clip->second.ended(fighter.shown.frame)) {
      continue;
    }
    const std::optional<RootStep> step = clip->second.stepAt(fighter.shown.frame);
    ++fighter.shown.frame;
    if (!step || fighter.rootHeld) {
      continue;
    }
    // ApplyMatrixLV by the root's matrix: the model's x and z axes turned to the facing.
    const std::int64_t fx = fighter.facing.x;
    const std::int64_t fz = fighter.facing.z;
    std::int64_t moveX = (step->side * fz) + (step->forward * fx);
    std::int64_t moveZ = (-step->side * fx) + (step->forward * fz);
    if (fighter.moveScalePercent != Hundred && fighter.pose == Pose::Walking) {
      moveX = moveX * fighter.moveScalePercent / Hundred;
      moveZ = moveZ * fighter.moveScalePercent / Hundred;
    }
    // anim.c: applyRootMomentum: no move along a way collisionGrace found blocked.
    for (std::int32_t quarter = 0; quarter < 4; ++quarter) {
      if ((fighter.blockedWays & (1U << static_cast<unsigned>(quarter))) == 0) {
        continue;
      }
      const Facing way = facingOf(quarter * QuarterTurn);
      if (static_cast<std::int64_t>(way.x) * moveX > 0) {
        moveX = 0;
      }
      if (static_cast<std::int64_t>(way.z) * moveZ > 0) {
        moveZ = 0;
      }
    }
    const std::int64_t x = moveX + fighter.rootRemainder.x;
    const std::int64_t z = moveZ + fighter.rootRemainder.z;
    const Point whole = wholeUnits(x, z);
    const TimingRules& timing = context.rules->timing;
    // An engine improvement: entityCheckCollision only looked at the forward part, and a clip that
    // goes sideways carried its fighter out of the picture (#595).
    if (step->side != 0 && context.ground != nullptr &&
        leavesScreenArea(*context.ground, timing, fighter.position,
                         {.x = fighter.position.x + whole.x, .z = fighter.position.z + whole.z},
                         fighter.combatant.radius, timing.combatAreaWidth,
                         timing.combatAreaHeight)) {
      continue;
    }
    fighter.position.x += whole.x;
    fighter.position.z += whole.z;
    fighter.rootRemainder = unitRemainder(x, z, whole);
  }
}

} // namespace dwe::game::battle
