#include "mechanics/movement/StepBlocking.hpp"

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
#include "mechanics/movement/movement.hpp"

namespace dwe::game::battle {

namespace {

// Without a ground, the combat area is the ruleset's arena radius around where the fighters
// started: a step may not go further out past it.
bool leavesArena(const BattleContext& context, Point from, Point to) {
  const Point center = context.state->arenaCenter;
  const std::int64_t radius = context.rules->timing.arenaRadius;
  const std::int64_t after = distanceSquared(to, center);
  return after > radius * radius && after > distanceSquared(from, center);
}

// How many steps ahead tells which way a step goes on the screen: far from the camera one step
// moves less than a pixel, and a fighter crept out of the picture unheld (#595).
constexpr std::int32_t StepsAhead = 16;

// map.c: hasMovedOutsideCombatArea: past the rectangle around the screen's centre and moving
// further out on either axis.
bool movesOutOfArea(ScreenPoint before, ScreenPoint after, ScreenPoint ahead, std::int32_t width,
                    std::int32_t height) {
  const std::int32_t halfWidth = width / 2;
  const std::int32_t halfHeight = height / 2;
  return (after.x < -halfWidth && ahead.x < before.x) ||
         (after.x > halfWidth && ahead.x > before.x) ||
         (after.y < -halfHeight && ahead.y < before.y) ||
         (after.y > halfHeight && ahead.y > before.y);
}

// The screen's rectangle as one step of a mover of `radius` reads it: whether a corner crosses it
// outward, and whether a corner could not be projected at all.
struct ScreenArea {
  bool leaves = false;
  bool unprojected = false;
};

ScreenArea screenAreaCheck(const BattleGround& ground, const TimingRules& timing, Point from,
                           Point to, std::int32_t radius, std::int32_t width, std::int32_t height) {
  // map.c: entityCheckCombatArea: the step leaves a rectangle of the screen. Two corners of the
  // mover's box are tested, as its loop over QUADRANTS ignores its inner index: the near left one
  // on the ground and the near right one corner_height up.
  const std::array<std::pair<std::int32_t, std::int32_t>, 2> corners{
      {{-radius, 0}, {radius, timing.combatAreaCornerHeight}}};
  const Point ahead{.x = from.x + ((to.x - from.x) * StepsAhead),
                    .z = from.z + ((to.z - from.z) * StepsAhead)};
  ScreenArea area;
  for (const auto& [side, lift] : corners) {
    const std::optional<ScreenPoint> before =
        ground.screenPointOf({.x = from.x + side, .z = from.z - radius}, lift);
    const std::optional<ScreenPoint> after =
        ground.screenPointOf({.x = to.x + side, .z = to.z - radius}, lift);
    if (!before || !after) {
      area.unprojected = true;
      continue;
    }
    const ScreenPoint further =
        ground.screenPointOf({.x = ahead.x + side, .z = ahead.z - radius}, lift).value_or(*after);
    area.leaves = area.leaves || movesOutOfArea(*before, *after, further, width, height);
  }
  return area;
}

} // namespace

bool leavesScreenArea(const BattleGround& ground, const TimingRules& timing, Point from, Point to,
                      std::int32_t radius, std::int32_t width, std::int32_t height) {
  return screenAreaCheck(ground, timing, from, to, radius, width, height).leaves;
}

namespace {

// The fighters' combat area (entityCheckCollision with the battle's width and height).
bool leavesCombatArea(const BattleContext& context, Point from, Point to, std::int32_t radius) {
  if (context.ground == nullptr) {
    return leavesArena(context, from, to);
  }
  const TimingRules& timing = context.rules->timing;
  const ScreenArea area = screenAreaCheck(*context.ground, timing, from, to, radius,
                                          timing.combatAreaWidth, timing.combatAreaHeight);
  if (area.leaves) {
    return true;
  }
  // map.c: entityCheckCombatArea always compared its rectangle: the original's maths gave a
  // number even for a corner behind the camera, so the step stayed held. The app's ground drops
  // those projections; without a fallback the fighter walks out of the fight, of the screen and
  // of the map unheld (the off-map fighters of #163). Keep it where a battle without any ground
  // is kept: inside the ruleset's arena radius of where the fighters started (an engine
  // improvement, docs/modules/game/battle.md).
  return area.unprojected && leavesArena(context, from, to);
}

// The leading edge of the mover's square, on each axis it moves along, against the square of
// half-side `reach` around `at` (map.c: entityCheckEntityCollision in battle, isRectInRect; edges
// touching count).
bool runsInto(Point from, Point to, std::int32_t radius, Point at, std::int64_t reach) {
  const std::int64_t west = at.x - reach;
  const std::int64_t east = at.x + reach;
  const std::int64_t north = at.z - reach;
  const std::int64_t south = at.z + reach;
  const auto overlaps = [&](std::int64_t x0, std::int64_t x1, std::int64_t z0, std::int64_t z1) {
    return x0 <= east && x1 >= west && z0 <= south && z1 >= north;
  };
  const std::int64_t left = static_cast<std::int64_t>(to.x) - radius;
  const std::int64_t right = static_cast<std::int64_t>(to.x) + radius;
  const std::int64_t near = static_cast<std::int64_t>(to.z) - radius;
  const std::int64_t far = static_cast<std::int64_t>(to.z) + radius;
  return (to.x < from.x && overlaps(left, left, near, far)) ||
         (to.x > from.x && overlaps(right, right, near, far)) ||
         (to.z < from.z && overlaps(left, right, near, near)) ||
         (to.z > from.z && overlaps(left, right, far, far));
}

// The walk clips (map.c: entityCheckCollision lets them through the player in battle).
bool walkClip(std::int32_t clip) {
  return clip == WalkClip || clip == WeakWalkClip;
}

// Where the step entityCheckCollision tests ends (map.c: entityMoveForward): a fighter with clips
// takes its clip's next forward step (the side one is not tested) from where its root motion
// stands, the fraction it carries included, rounded down like applyRootMomentum; one without clips
// walks the ruleset's speed.
Point stepTarget(const BattleContext& context, const Fighter& fighter, Facing facing) {
  if (!fighter.clips) {
    return stepFrom(fighter.position, facing, context.rules->timing.walkSpeed);
  }
  const std::int64_t forward = nextRootStep(fighter).value_or(RootStep{}).forward;
  const Point step = wholeUnits((forward * facing.x) + fighter.rootRemainder.x,
                                (forward * facing.z) + fighter.rootRemainder.z);
  return {.x = fighter.position.x + step.x, .z = fighter.position.z + step.z};
}

// What stops a fighter's next step if it faces `facing` (map.c: entityCheckCollision): the combat
// area, the map, then the other fighters still standing but `ignored` (its source argument) and,
// `withPlayer`, the player (a step of a clip other than a walk).
Blocker blockerAhead(const BattleContext& context, FighterId id, Facing facing,
                     bool withPlayer = false, std::optional<FighterId> ignored = std::nullopt) {
  const Fighter& fighter = context.fighter(id);
  const std::int32_t radius = fighter.combatant.radius;
  const Point from = fighter.position;
  const Point to = stepTarget(context, fighter, facing);
  if (leavesCombatArea(context, from, to, radius)) {
    return Blocker::CombatArea;
  }
  if (context.ground != nullptr && context.ground->blocksStep(from, to, radius)) {
    return Blocker::Map;
  }
  const std::vector<Fighter>& fighters = context.state->fighters;
  for (FighterId other = 0; other < fighters.size(); ++other) {
    const Fighter& them = fighters[other];
    if (other != id && other != ignored && them.hp > 0 &&
        runsInto(from, to, radius, them.position, them.combatant.radius)) {
      return Blocker::Fighter;
    }
  }
  if (withPlayer && !context.state->tamerless &&
      runsInto(from, to, radius, context.state->tamer, context.rules->timing.retreatRadius)) {
    return Blocker::Fighter;
  }
  return Blocker::None;
}

} // namespace

// map.c: entityCheckCollision on the fighter itself: what stops its next step facing `facing`.
// The test lets the fighter's root step go again (it clears animFlag bits 1 and 3 to 6): a fighter
// that turns away from what blocked it walks on the same frame.
Blocker checkStep(BattleContext& context, FighterId id, Facing facing,
                  std::optional<FighterId> ignored) {
  Fighter& fighter = context.fighter(id);
  fighter.rootHeld = false;
  fighter.blockedWays = 0;
  return blockerAhead(context, id, facing, false, ignored);
}

namespace {

bool freeAt(BattleContext& context, FighterId id, std::int32_t angle,
            std::optional<FighterId> ignored = std::nullopt) {
  return checkStep(context, id, facingOf(angle), ignored) == Blocker::None;
}

// map.c: COLLISION_GRACE_ROTATION: where a blocked fighter tries to turn, by the eighth of a turn
// it faces.
constexpr std::array<std::array<std::int32_t, 4>, 8> GraceTurns{{{0, 0x400, 0xc00, 0x800},
                                                                 {0x400, 0, 0x800, 0xc00},
                                                                 {0x400, 0x800, 0, 0xc00},
                                                                 {0x800, 0x400, 0xc00, 0},
                                                                 {0x800, 0xc00, 0x400, 0},
                                                                 {0xc00, 0x800, 0, 0x400},
                                                                 {0xc00, 0, 0x800, 0x400},
                                                                 {0, 0xc00, 0x400, 0x800}}};
// collisionGrace: the largest turn a frame toward a free way, and the nudge when there is none.
constexpr std::int32_t GraceTurnStep = 0x50;
constexpr std::int32_t GraceNudge = 32;

} // namespace

// map.c: collisionGrace: a blocked fighter turns a little toward the first free way of its
// eighth of a turn, or nudges its facing when every way is blocked; `ignored` does not block it.
void collisionGrace(BattleContext& context, FighterId id, std::optional<FighterId> ignored) {
  Fighter& fighter = context.fighter(id);
  if (checkStep(context, id, fighter.facing, ignored) == Blocker::None) {
    return;
  }
  const std::int32_t start = angleOf(fighter.facing);
  std::uint8_t blocked = 0;
  for (const std::int32_t way :
       GraceTurns.at(static_cast<std::size_t>(start / (QuarterTurn / 2)))) {
    if (freeAt(context, id, way, ignored)) {
      fighter.facing = facingOf(turnToward(start, way, GraceTurnStep));
      // The turn is partial, so the step may still lean into a way found blocked: the root step
      // drops that part of it (animFlag |= flags).
      fighter.blockedWays = blocked;
      return;
    }
    blocked |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(way / QuarterTurn));
  }
  fighter.facing = facingOf(start + GraceNudge);
  fighter.rootHeld = true;
}

namespace {

// BTL_findUnblockedRotation: the sweeps of three eighths tried from the quarter a fighter faces.
constexpr std::int32_t SweepSteps = 3;

// battle_main.c: BTL_findUnblockedRotation: a fighter that would leave the combat area looks for a
// free sweep of three eighths of a turn from the quarter it faces and turns somewhere in it; any
// other block, or no free sweep, goes back to `original` and the grace turn.
void findUnblockedTurn(BattleContext& context, FighterId id, Blocker hit, std::int32_t original) {
  Fighter& fighter = context.fighter(id);
  const auto grace = [&] {
    fighter.facing = facingOf(original);
    collisionGrace(context, id);
  };
  if (hit != Blocker::CombatArea) {
    grace();
    return;
  }
  const std::int32_t quarter = (angleOf(fighter.facing) / QuarterTurn) * QuarterTurn;
  std::int32_t sweep = quarter + HalfTurn;
  bool fromFree = true;
  if (freeAt(context, id, quarter)) {
    sweep = quarter + HalfTurn + QuarterTurn;
  } else if (freeAt(context, id, quarter + QuarterTurn)) {
    sweep = quarter + QuarterTurn;
  } else {
    fromFree = false;
  }
  std::int32_t step = 0;
  while (step < SweepSteps && freeAt(context, id, sweep + (step * QuarterTurn / 2))) {
    ++step;
  }
  if (step != SweepSteps) {
    grace();
    return;
  }
  if (!fromFree && freeAt(context, id, original + HalfTurn)) {
    fighter.facing = facingOf(original + HalfTurn);
    return;
  }
  const std::int32_t turn = wrapAngle(sweep + context.random->below(QuarterTurn));
  if (freeAt(context, id, turn)) {
    fighter.facing = facingOf(turn);
    return;
  }
  grace();
}

// The largest turn a frame of a fighter that backs away after a collision (BTL_backAwayFromTarget).
constexpr std::int32_t BackingTurnStep = 20;

} // namespace

// battle_main.c: BTL_backAwayFromTarget: a fighter turns its back on its target. Once a step
// backing away hit something it turns gradually instead: sideways when it faces the way the target
// does, else toward its back; failing that it keeps its facing and looks for a free way.
void turnAway(BattleContext& context, FighterId id, std::int32_t original, std::int32_t away,
              std::int32_t targetAngle) {
  Fighter& fighter = context.fighter(id);
  if (!fighter.collidedWhileBacking) {
    fighter.facing = facingOf(away);
    const Blocker hit = checkStep(context, id, fighter.facing);
    if (hit != Blocker::None) {
      fighter.collidedWhileBacking = true;
      findUnblockedTurn(context, id, hit, original);
    }
    return;
  }
  if (original == targetAngle) {
    for (const std::int32_t side : {original + QuarterTurn, original + HalfTurn + QuarterTurn}) {
      if (freeAt(context, id, side)) {
        fighter.facing = facingOf(side);
        return;
      }
    }
  } else {
    const std::int32_t turned = turnToward(original, away, BackingTurnStep);
    if (freeAt(context, id, turned)) {
      fighter.facing = facingOf(turned);
      return;
    }
  }
  fighter.facing = facingOf(original);
  const Blocker hit = checkStep(context, id, fighter.facing);
  if (hit != Blocker::None) {
    findUnblockedTurn(context, id, hit, original);
  }
}

// Moves a fighter `step` units along its facing if nothing stops the step (battle_main.c:
// BTL_tickFighterAction freezes the walk while entityCheckCollision finds something ahead). A
// fighter with clips walks by its walk clip's root motion instead (tickRootMotion), which the
// frame's step test holds; an ungated walk lets it go (BTL_tickMeleeAttack clears animFlag bit 1).
void moveAlongFacing(BattleContext& context, FighterId id, std::int32_t step, bool gated) {
  Fighter& fighter = context.fighter(id);
  fighter.pose = Pose::Walking;
  if (fighter.clips) {
    if (!gated) {
      fighter.rootHeld = false;
    }
    return;
  }
  if (gated && blockerAhead(context, id, fighter.facing) != Blocker::None) {
    return;
  }
  if (fighter.moveScalePercent != Hundred) {
    step = step * fighter.moveScalePercent / Hundred;
  }
  fighter.position = stepFrom(fighter.position, fighter.facing, step);
}

void testRootStep(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (!fighter.clips) {
    return;
  }
  fighter.blockedWays = 0;
  fighter.rootHeld =
      blockerAhead(context, id, fighter.facing, !walkClip(fighter.shown.clip)) != Blocker::None;
}

namespace {

// The original's screen, 320 x 240, from its centre.
constexpr std::int32_t HalfScreenWidth = 160;
constexpr std::int32_t HalfScreenHeight = 120;

// Whether none of the fighter, from its feet to its head, is on the screen.
bool outOfView(const BattleGround& ground, const Fighter& fighter) {
  const std::optional<ScreenPoint> feet = ground.screenPointOf(fighter.position, 0);
  const std::optional<ScreenPoint> head =
      ground.screenPointOf(fighter.position, fighter.combatant.height);
  if (!feet || !head) {
    return false;
  }
  return std::max(feet->x, head->x) < -HalfScreenWidth ||
         std::min(feet->x, head->x) > HalfScreenWidth ||
         std::max(feet->y, head->y) < -HalfScreenHeight ||
         std::min(feet->y, head->y) > HalfScreenHeight;
}

// The nearest fighter in the picture, or where the fight started when nobody is.
Point nearestInView(const BattleContext& context, const Fighter& lost) {
  std::optional<Point> nearest;
  for (const Fighter& other : context.state->fighters) {
    if (!other.gone() && !outOfView(*context.ground, other) &&
        (!nearest || distanceSquared(lost.position, other.position) <
                         distanceSquared(lost.position, *nearest))) {
      nearest = other.position;
    }
  }
  return nearest.value_or(context.state->arenaCenter);
}

} // namespace

void returnToView(BattleContext& context) {
  if (context.ground == nullptr) {
    return;
  }
  const std::int64_t step = context.rules->timing.unseenReturnStep;
  for (Fighter& fighter : context.state->fighters) {
    if (fighter.fainted || fighter.gone() || !outOfView(*context.ground, fighter)) {
      continue;
    }
    const Point toward = nearestInView(context, fighter);
    const std::int64_t distance = integerSqrt(distanceSquared(fighter.position, toward));
    if (distance <= step) {
      continue;
    }
    fighter.position.x +=
        static_cast<std::int32_t>((toward.x - fighter.position.x) * step / distance);
    fighter.position.z +=
        static_cast<std::int32_t>((toward.z - fighter.position.z) * step / distance);
  }
}

} // namespace dwe::game::battle
