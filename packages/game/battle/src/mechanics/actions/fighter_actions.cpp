#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "core/battle_system.hpp"
#include "mechanics/actions/actions.hpp"
#include "mechanics/animation/animation.hpp"
#include "mechanics/attacks/attacks.hpp"
#include "mechanics/decisions/decisions.hpp"
#include "mechanics/movement/movement.hpp"
#include "mechanics/status/status.hpp"

namespace dwe::game::battle {

namespace {

// A wait ends when its counter drops under this (battle_main.c: cooldown < 2).
constexpr std::int32_t WaitEndsBelow = 2;
constexpr std::int32_t Hundred = 100;

// battle_main.c: BTL_tickAttackState: a counter aimed at a fighter holds its attack still.
bool heldByCounter(const BattleContext& context, FighterId id) {
  for (FighterId other = 0; other < context.state->fighters.size(); ++other) {
    const Fighter& fighter = context.state->fighters[other];
    if (other != id && fighter.attack && context.moves->at(fighter.attack->move).counter &&
        fighter.attack->target == id) {
      return true;
    }
  }
  return false;
}

// battle_main.c: BTL_tickMeleeAttack: walks up to the target and strikes in contact.
void tickMeleeAttack(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (!fighter.target) {
    walkForward(context, id);
    return;
  }
  const Fighter& target = context.fighter(*fighter.target);
  const bool inContact = distanceSquared(fighter.position, target.position) <=
                         contactRangeSquared(context, id, *fighter.target);
  if (!inContact && !context.state->frozenByFinisher()) {
    approach(context, id, *fighter.target);
    return;
  }
  if (inContact) {
    standIdle(fighter);
  }
  const std::optional<MoveRef> queued = fighter.queuedMove;
  if (queued && clearToAttack(context, id, *queued)) {
    beginAttack(context, id);
  }
}

// battle_main.c: BTL_tickRangedAttack: keeps the move's distance, then shoots.
void tickRangedAttack(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  const PacingRules& pacing = context.rules->pacing;
  if (fighter.outOfRangeFrames > pacing.rangedPatienceFrames) {
    startQueuedMove(context, id);
    fighter.outOfRangeFrames = 0;
    return;
  }
  if (context.state->finisher.fighter == id || !fighter.target ||
      (!fighter.queuedMove && !fighter.status.flattened)) {
    startQueuedMove(context, id);
    return;
  }
  const Fighter& target = context.fighter(*fighter.target);
  const MoveRef move = fighter.queuedMove && !fighter.status.flattened
                           ? *fighter.queuedMove
                           : context.moves->flattenedShot();
  const std::int64_t total =
      context.moves->at(move).distanceSquared + contactRangeSquared(context, id, *fighter.target);
  const std::int64_t band = total * pacing.rangedBandPercent / Hundred;
  const std::int64_t distance = distanceSquared(fighter.position, target.position);
  if (distance > total + band) {
    walkToward(context, id, target.position);
    ++fighter.outOfRangeFrames;
    return;
  }
  if (distance < total - band) {
    backAwayFrom(context, id, *fighter.target);
    ++fighter.outOfRangeFrames;
    return;
  }
  fighter.outOfRangeFrames = 0;
  standIdle(fighter);
  if (fighter.status.flattened && context.state->frame % pacing.flattenedShotEveryFrames != 0) {
    lookAt(fighter, target.position);
    return;
  }
  startQueuedMove(context, id);
}

// The queued move by its reach (battle_main.c: BTL_tickQueuedMove and the same switch in
// BTL_tickConfusedState).
void tickByRange(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (!fighter.queuedMove) {
    standIdle(fighter);
    return;
  }
  switch (static_cast<MoveRange>(fighter.moveRange)) {
  case MoveRange::Melee:
    tickMeleeAttack(context, id);
    break;
  case MoveRange::Ranged:
  case MoveRange::Area:
    tickRangedAttack(context, id);
    break;
  case MoveRange::Self:
    standIdle(fighter);
    startQueuedMove(context, id);
    break;
  case MoveRange::None:
    break;
  }
}

// The pacing of a fighter waiting for its move: by its charge mode it keeps its distance, stands or
// backs away.
void paceWhileWaiting(BattleContext& context, FighterId id, bool standInNormalMode) {
  Fighter& fighter = context.fighter(id);
  if (!fighter.target) {
    standIdle(fighter);
    return;
  }
  const Point targetAt = context.fighter(*fighter.target).position;
  switch (fighter.chargeMode) {
  case ChargeMode::Aggressive:
    keepDistance(context, id, *fighter.target);
    break;
  case ChargeMode::Normal:
    if (standInNormalMode) {
      standIdle(fighter);
      lookAt(fighter, targetAt);
    } else {
      keepDistance(context, id, *fighter.target);
    }
    break;
  case ChargeMode::Cautious:
    backAwayFrom(context, id, *fighter.target);
    break;
  }
}

// battle_main.c: BTL_tickChargeState: waits until the speed reserve allows the queued move.
void tickChargeState(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  const bool moved = context.state->commanded(id) && followMoveCommand(context, id);
  if (fighter.cooldown != 0) {
    if (!moved) {
      paceWhileWaiting(context, id, true);
    }
    if (fighter.cooldown < WaitEndsBelow) {
      fighter.planned = false;
      fighter.chargingUp = false;
      fighter.cooldown = 0;
    }
    return;
  }
  if (moved) {
    return;
  }
  const std::int32_t cap = context.rules->speedReserve.cap;
  switch (fighter.chargeMode) {
  case ChargeMode::Aggressive:
    standIdle(fighter);
    if (fighter.target) {
      lookAt(fighter, context.fighter(*fighter.target).position);
    }
    if (fighter.speedReserve > 0) {
      fighter.chargingUp = false;
    }
    break;
  case ChargeMode::Normal: {
    paceWhileWaiting(context, id, false);
    const std::int32_t power =
        fighter.queuedMove ? context.moves->at(*fighter.queuedMove).power : 0;
    if (fighter.speedReserve == cap || fighter.speedReserve >= power) {
      fighter.chargingUp = false;
    }
    break;
  }
  case ChargeMode::Cautious:
    paceWhileWaiting(context, id, false);
    if (fighter.speedReserve == cap) {
      fighter.chargingUp = false;
    }
    break;
  }
}

// battle_main.c: BTL_tickCooldownState: the pause after an attack.
void tickCooldownState(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  paceWhileWaiting(context, id, false);
  if (fighter.cooldown < WaitEndsBelow) {
    fighter.planned = false;
    fighter.coolingDown = false;
    fighter.cooldown = 0;
  }
}

// battle_main.c: BTL_tickConfusedState: wanders and swings at whatever is in front.
void tickConfusedState(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (fighter.coolingDown || fighter.chargingUp) {
    turnAtRandom(context, fighter);
    walkForward(context, id);
    if (fighter.cooldown < WaitEndsBelow) {
      fighter.coolingDown = false;
      fighter.cooldown = 0;
    }
    return;
  }
  if (!fighter.target) {
    turnAtRandom(context, fighter);
    walkForward(context, id);
    if (!fighter.queuedMove ||
        !context.random->chance(context.rules->partnerAi.confusedSwingPercent)) {
      return;
    }
    standIdle(fighter);
    startQueuedMove(context, id);
    return;
  }
  tickByRange(context, id);
}

// battle_main.c: BTL_tickSenileState: the fighter ignores everything for a while.
void tickDisobeyState(Fighter& fighter) {
  --fighter.disobeyFrames;
  if (fighter.disobeyFrames <= 0) {
    fighter.disobeyFrames = 0;
    fighter.planned = false;
    fighter.disobeying = false;
    standIdle(fighter);
    return;
  }
  fighter.pose = Pose::Disobeying;
}

// battle_main.c: BTL_tickAttackState.
void tickAttackState(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (heldByCounter(context, id) || !fighter.attack) {
    return;
  }
  ActiveAttack& attack = *fighter.attack;
  ++attack.frame;
  if (!attack.released && attack.frame >= attack.releaseFrame) {
    attack.released = true;
    releaseAttack(context, id);
  }
  if (attack.frame >= attack.length) {
    endAnimation(context, id);
  }
}

// battle_main.c: BTL_tickHitState: the reaction holds still while the fighter cannot be hit, then
// plays.
// With the fighter's clips, the reaction lasts as long as its clip plays.
void tickHitState(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (fighter.invulnerableFrames > 0) {
    --fighter.invulnerableFrames;
    return;
  }
  const std::int32_t clip = fighter.blocking        ? BlockClip
                            : fighter.hitFromBehind ? HitFromBehindClip
                                                    : HitClip;
  if (const std::optional<bool> ended = clipEnded(fighter, clip);
      ended && fighter.shown.clip == clip) {
    if (*ended) {
      endAnimation(context, id);
    }
    return;
  }
  if (fighter.poseFrames > 0) {
    --fighter.poseFrames;
  }
  if (fighter.poseFrames == 0) {
    endAnimation(context, id);
  }
}

void tickFighter(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (fighter.fainted) {
    // With the fighter's clips, the faint lasts as long as its clip plays.
    const std::optional<bool> ended = clipEnded(fighter, FaintClip);
    if (fighter.pose == Pose::Fainting &&
        (ended && fighter.shown.clip == FaintClip ? *ended : --fighter.poseFrames <= 0)) {
      fighter.poseFrames = 0;
      fighter.pose = Pose::Fainted;
    }
    return;
  }
  // A Folder order steps its fighter in tickDecisions, after its own root step test.
  if (!context.state->folder || !context.state->commanded(id)) {
    testRootStep(context, id);
  }
  if (fighter.attack) {
    tickAttackState(context, id);
    return;
  }
  if (fighter.knockedBack || fighter.blocking) {
    tickHitState(context, id);
    return;
  }
  if (fighter.moveRange == -1) {
    return;
  }
  if (fighter.status.stunned && !fighter.status.flattened) {
    fighter.pose = Pose::Stunned;
    return;
  }
  if (frozenFor(context, id)) {
    standIdle(fighter);
    return;
  }
  if (fighter.status.flattened) {
    if (!context.state->commanded(id) || !followMoveCommand(context, id)) {
      tickRangedAttack(context, id);
    }
  } else if (fighter.status.confused) {
    tickConfusedState(context, id);
  } else if (fighter.disobeying) {
    tickDisobeyState(fighter);
  } else if (fighter.chargingUp) {
    tickChargeState(context, id);
  } else if (fighter.coolingDown) {
    tickCooldownState(context, id);
  } else if (!context.state->commanded(id) || !followMoveCommand(context, id)) {
    tickByRange(context, id);
  }
}

} // namespace

std::int64_t longestReach(const BattleContext& context, FighterId id) {
  std::int64_t reach = 0;
  for (const std::optional<MoveRef>& move : context.fighter(id).moves) {
    if (move) {
      reach = std::max(reach, context.moves->at(*move).distanceSquared);
    }
  }
  return reach;
}

bool followMoveCommand(BattleContext& context, FighterId id) {
  if (context.state->frozenByFinisher()) {
    return false;
  }
  Fighter& partner = context.fighter(id);
  switch (context.state->commandsOf(id).current) {
  case Command::Flee:
    walkToward(context, id, context.state->tamerOf(id));
    return true;
  case Command::Defend:
    standIdle(partner);
    if (partner.target) {
      lookAt(partner, context.fighter(*partner.target).position);
    }
    return true;
  case Command::Distance: {
    if (!partner.target) {
      standIdle(partner);
      return true;
    }
    const Fighter& target = context.fighter(*partner.target);
    std::int64_t reach = longestReach(context, *partner.target);
    reach += context.rules->spacing.keepAwayMarginSquared;
    if (isWalking(partner)) {
      reach += context.rules->spacing.keepAwayWalkingSquared;
    }
    if (distanceSquared(partner.position, target.position) < reach) {
      backAwayFrom(context, id, *partner.target);
    } else {
      standIdle(partner);
      lookAt(partner, target.position);
    }
    return true;
  }
  default:
    return false;
  }
}

void tickFighterStates(BattleContext& context) {
  BattleState& state = *context.state;
  if (state.sharedCooldown > 0) {
    --state.sharedCooldown;
  }
  if (state.rivalSharedCooldown > 0) {
    --state.rivalSharedCooldown;
  }
  for (FighterId id = 0; id < state.fighters.size(); ++id) {
    addFinisherProgress(context, id, context.rules->finisher.perFrame);
    tickFighter(context, id);
  }
  // BTL_tickAttackHits takes the hits the effects registered on the frame before: the effects
  // touch their targets later in the frame (BTL_battleTickFrame: tickObjects, addAttackObject), so
  // a touch on frame t lands on frame t + 1.
  tickAttackHits(context);
  tickAttacksInFlight(context);
  tickFlattenedShots(context);
  tickStatusEffects(context);
}

} // namespace dwe::game::battle
