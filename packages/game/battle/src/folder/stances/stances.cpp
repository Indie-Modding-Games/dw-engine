#include "folder/stances/stances.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>

#include "folder/BattleFormulas.hpp"
#include "folder/fighters.hpp"
#include "folder/folder.hpp"
#include "mechanics/actions/actions.hpp"
#include "mechanics/decisions/decisions.hpp"
#include "mechanics/movement/movement.hpp"

namespace dwe::game::battle {

namespace {

constexpr std::int32_t Hundred = 100;
// Distance keeps the fighter between this share of its preferred distance (squared) and all of it.
constexpr std::int64_t DistanceBandPercent = 80;

// The squared distance at which `move` reaches `target` from `id`.
std::int64_t reachOf(const BattleContext& context, FighterId id, FighterId target,
                     const BattleMove& move) {
  const std::int64_t contact = contactRangeSquared(context, id, target);
  return move.range == MoveRange::Melee ? contact : move.distanceSquared + contact;
}

// The foe a guard covers its ward from: the nearest one aiming at the ward, else its nearest foe.
std::optional<FighterId> threatTo(const BattleContext& context, FighterId ward) {
  const Point at = context.fighter(ward).position;
  std::optional<FighterId> threat;
  std::int64_t nearest = 0;
  for (FighterId other = 0; other < context.state->fighters.size(); ++other) {
    if (!validFoe(context, ward, other) || context.fighter(other).target != ward) {
      continue;
    }
    const std::int64_t away = distanceSquared(at, context.fighter(other).position);
    if (!threat || away < nearest) {
      threat = other;
      nearest = away;
    }
  }
  return threat ? threat : nearestFoe(context, ward);
}

// The stance goes to `stance`, with the change's event and the delay before the next one.
void applyStance(BattleContext& context, FighterId side, Stance stance) {
  FolderFighter& own = folderFighter(context, side);
  own.stance = stance;
  context.state->commandsOf(side).current = stanceCommand(stance);
  own.stanceDelayFrames = own.stanceDelayLength =
      folder::stanceDelayFrames(folderRules(context), context.fighter(side).stats.speed);
  context.emit({.kind = EventKind::StanceChanged,
                .fighter = side,
                .other = std::nullopt,
                .move = std::nullopt,
                .amount = static_cast<std::int32_t>(stance),
                .status = StatusEffect::None,
                .command = Command::None});
}

// The stance a technique leaves Guard at: a melee one walks in, the rest hold their ground.
Stance stanceOfTechnique(const BattleMove& move) {
  return move.range == MoveRange::Melee ? Stance::Aggressive : Stance::Hold;
}

} // namespace

void face(const BattleContext& context, FighterId id, FighterId target) {
  Fighter& fighter = context.fighter(id);
  standIdle(fighter);
  if (target != id) {
    lookAt(fighter, context.fighter(target).position);
  }
}

void moveByStance(BattleContext& context, FighterId id) {
  Fighter& self = context.fighter(id);
  if (!validFoe(context, id, self.target)) {
    setTarget(context, id, nearestFoe(context, id));
  }
  if (!self.target) {
    standIdle(self);
    return;
  }
  const FighterId target = *self.target;
  const std::int64_t distance = distanceSquared(self.position, context.fighter(target).position);
  const std::int64_t contact = contactRangeSquared(context, id, target);
  switch (folderFighter(context, id).effectiveStance()) {
  case Stance::Aggressive:
    if (distance > contact) {
      approach(context, id, target);
    } else {
      face(context, id, target);
    }
    return;
  case Stance::Hold:
    face(context, id, target);
    return;
  case Stance::Distance: {
    const std::int64_t reach = longestReach(context, id);
    const std::int64_t preferred = (reach > 0 ? reach : contact * 3) + contact;
    if (distance < preferred * DistanceBandPercent / Hundred) {
      backAwayFrom(context, id, target);
    } else if (distance > preferred) {
      walkToward(context, id, context.fighter(target).position);
    } else {
      face(context, id, target);
    }
    return;
  }
  case Stance::Guard: {
    std::optional<FighterId> ward;
    std::int64_t nearest = 0;
    for (const FighterId other : context.state->partnersIn()) {
      const std::int64_t away = distanceSquared(self.position, context.fighter(other).position);
      if (other != id && standing(context, other) && (!ward || away < nearest)) {
        ward = other;
        nearest = away;
      }
    }
    const std::optional<FighterId> threat = ward ? threatTo(context, *ward) : std::nullopt;
    if (!threat) {
      face(context, id, target);
      return;
    }
    const auto cover =
        static_cast<std::int32_t>(integerSqrt(contactRangeSquared(context, id, *ward)));
    const Point post =
        bodyPointToward(context.fighter(*ward).position, context.fighter(*threat).position, cover);
    const std::int64_t radius = self.combatant.radius;
    if (distanceSquared(self.position, post) > radius * radius) {
      walkToward(context, id, post);
    } else {
      face(context, id, *threat);
    }
    return;
  }
  }
}

bool inReach(const BattleContext& context, FighterId id, FighterId target, const BattleMove& move) {
  const std::int64_t reach = reachOf(context, id, target, move);
  const std::int64_t band = move.range == MoveRange::Melee
                                ? 0
                                : reach * context.rules->pacing.rangedBandPercent / Hundred;
  return distanceSquared(context.fighter(id).position, context.fighter(target).position) <=
         reach + band;
}

bool positionFor(BattleContext& context, FighterId id, FighterId target, const BattleMove& move,
                 bool pointBlank) {
  if (target == id || move.range == MoveRange::Self || move.range == MoveRange::None) {
    face(context, id, target);
    return true;
  }
  const Fighter& self = context.fighter(id);
  const std::int64_t distance = distanceSquared(self.position, context.fighter(target).position);
  const std::int64_t wanted =
      pointBlank ? contactRangeSquared(context, id, target) : reachOf(context, id, target, move);
  if (distance <= std::min(wanted, reachOf(context, id, target, move))) {
    face(context, id, target);
    return true;
  }
  approach(context, id, target);
  return false;
}

Command stanceCommand(Stance stance) {
  switch (stance) {
  case Stance::Aggressive:
    return Command::Attack;
  case Stance::Hold:
    return Command::Moderate;
  case Stance::Distance:
    return Command::Distance;
  case Stance::Guard:
    return Command::Defend;
  }
  return Command::Attack;
}

void folderStartStance(BattleContext& context, Stance stance, FighterId side) {
  folderFighter(context, side).stance = stance;
  context.state->commandsOf(side).current = stanceCommand(stance);
}

void folderSetStance(BattleContext& context, Stance stance, FighterId side) {
  FolderFighter& own = folderFighter(context, side);
  // The same stance asks for nothing, and while the last change's delay runs the next does not
  // apply yet.
  if (own.stance == stance || own.stanceDelayFrames > 0) {
    return;
  }
  applyStance(context, side, stance);
}

// The drop applies even while the delay runs — it is the technique's cost — and restarts it.
void folderDropGuard(BattleContext& context, FighterId side, const BattleMove& move) {
  FolderFighter& own = folderFighter(context, side);
  const Stance stance = stanceOfTechnique(move);
  if (own.stance != Stance::Guard || own.stance == stance) {
    return;
  }
  applyStance(context, side, stance);
}

} // namespace dwe::game::battle
