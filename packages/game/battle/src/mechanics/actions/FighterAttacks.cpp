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

// The freeze ends; the partner's charge stays for the damage of a shot still on its way.
void endFinisher(BattleState& state) {
  state.finisher.fighter.reset();
  state.finisher.auraFrames = 0;
  state.finisher.charging = false;
}

// The aura of the finisher counts down; true while it still plays. The charge gauge goes with it
// (command_menu.c: BTL_initializeFinisherChargeup gives it 0x50 frames, as many as the aura's
// BTL_FINISHER_TIMER; BTL_renderFinisherChargeup removes it once they run out, before the move
// starts): the presses count from the aura's first frame to the one before its timer ends.
bool auraPlaying(BattleContext& context, FighterId id) {
  FinisherState& finisher = context.state->finisher;
  if (finisher.auraFrames <= 0) {
    return false;
  }
  if (--finisher.auraFrames == 0) {
    finisher.charging = false;
  }
  Fighter& fighter = context.fighter(id);
  if (fighter.target) {
    lookAt(fighter, context.fighter(*fighter.target).position);
  }
  return true;
}

// The finisher's aura starts: everyone else freezes until its attack ends (battle_main.c:
// BTL_startQueuedMove, command_menu.c: BTL_initializeFinisherChargeup).
void beginFinisher(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  FinisherState& finisher = context.state->finisher;
  finisher.fighter = id;
  finisher.auraFrames = context.rules->finisher.auraFrames;
  finisher.charging = false;
  // BTL_FINISHER_AURA_ID = BTL_addFinisherAura(entity, 0x50): the aura lasts as long as the
  // freeze.
  if (context.visuals != nullptr) {
    finisher.auraSlot = context.visuals->addFinisherAura(id, finisher.auraFrames);
  }
  if (context.state->commanded(id)) {
    finisher.charge = 0;
    // A versus finisher takes no charge presses (vs_main.c: VS_rollAttackOutcome reads a charge
    // that stays 0).
    finisher.charging = !context.state->versus();
    fighter.finisherProgress = 0;
    CommandState& commands = context.state->commandsOf(id);
    commands.buffered = Command::YourCall;
    commands.current = Command::YourCall;
  }
  if (fighter.target) {
    lookAt(fighter, context.fighter(*fighter.target).position);
  }
  fighter.pose = Pose::Charging;
  context.emit({.kind = EventKind::FinisherStarted,
                .fighter = id,
                .other = fighter.target,
                .move = fighter.queuedMove,
                .amount = 0,
                .status = StatusEffect::None,
                .command = Command::None});
}

// The shared cooldown a fighter's moves wait on: everyone's, or in a tournament match its side's
// (std_main.c: FLEE_DISABLED[1] for the partner, P2_AOE_TIMER for the rival).
std::int32_t& sharedCooldownOf(const BattleContext& context, FighterId id) {
  BattleState& state = *context.state;
  return state.matchClock && id != PartnerId ? state.rivalSharedCooldown : state.sharedCooldown;
}

// battle_main.c: BTL_isMoveOnCooldown: a move of the shared group waits while one of the group just
// ran. std_main.c: STD_selectMoveTarget, the tournament's copy: each side waits on its own move,
// and also while the other fighter attacks with a move of the group.
bool sharedCooldownBlocks(const BattleContext& context, FighterId id, MoveRef move) {
  if (!context.moves->at(move).sharedCooldown) {
    return false;
  }
  if (sharedCooldownOf(context, id) > 0) {
    return true;
  }
  if (!context.state->matchClock) {
    return false;
  }
  const std::vector<Fighter>& fighters = context.state->fighters;
  for (FighterId other = 0; other < fighters.size(); ++other) {
    const std::optional<ActiveAttack>& attack = fighters[other].attack;
    if (other != id && attack && context.moves->at(attack->move).sharedCooldown) {
      return true;
    }
  }
  return false;
}

// The flattened fighter's shot: its own short animation and no cost (battle_main.c:
// BTL_startQueuedMove, BTL_tickFighterAction).
void beginFlattenedShot(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  const PacingRules& pacing = context.rules->pacing;
  fighter.attack = ActiveAttack{.move = context.moves->flattenedShot(),
                                .target = fighter.target,
                                .frame = 0,
                                .length = pacing.flattenedShotFrames,
                                .releaseFrame = pacing.flattenedShotReleaseFrame,
                                .released = false,
                                .followed = false};
  fighter.pose = Pose::Attacking;
  context.emit({.kind = EventKind::AttackStarted,
                .fighter = id,
                .other = fighter.target,
                .move = fighter.attack->move,
                .amount = 0,
                .status = StatusEffect::None,
                .command = Command::None});
}

// battle_main.c: BTL_setupMoveExecution: the target the move needs, and whom the move itself aims
// at. A support move aims at its user (BATTLE_TARGETED_DIGIMON) and leaves the fighter's target
// (targetId) alone, so its next attack still goes for its foe.
std::optional<FighterId> aimMove(BattleContext& context, FighterId id, const BattleMove& move) {
  Fighter& fighter = context.fighter(id);
  if (move.range == MoveRange::Self) {
    return id;
  }
  if (fighter.target || !move.needsTarget) {
    return fighter.target;
  }
  if (context.state->versus()) {
    setTarget(context, id, id == PartnerId ? RivalId : PartnerId);
  } else if (!context.state->isPlayerSide(id)) {
    setTarget(context, id, enemyTargetOf(context, id));
  } else {
    for (FighterId enemy = 1; enemy <= context.state->enemyCount(); ++enemy) {
      if (!context.fighter(enemy).defeated()) {
        setTarget(context, id, enemy);
      }
    }
  }
  return fighter.target;
}

// The move's MP: a commanded fighter's waits for the strip, the others pay at once and show the
// player the moves they could learn.
void payForMove(BattleContext& context, FighterId id, MoveRef ref, const BattleMove& move) {
  Fighter& fighter = context.fighter(id);
  if (context.state->commanded(id)) {
    if (!move.finisher) {
      fighter.pendingMp += context.system->commandedMpCost(context, id, ref);
    }
    return;
  }
  const bool free =
      context.state->scripted && context.rules->quirks.on(quirk::ScriptedEnemiesFreeMp);
  if (!move.finisher && !free) {
    fighter.mp -= move.mpCost;
  }
  std::vector<MoveRef>& seen = context.state->seenMoves;
  if (move.learnable && std::ranges::find(seen, ref) == seen.end() &&
      std::cmp_less(seen.size(), context.rules->rewards.trackedMoves)) {
    seen.push_back(ref);
  }
}

} // namespace

bool frozenFor(const BattleContext& context, FighterId id) {
  return context.state->frozenByFinisher() && context.state->finisher.fighter != id;
}

bool clearToAttack(BattleContext& context, FighterId id, MoveRef move) {
  if (context.state->frozenByFinisher()) {
    if (frozenFor(context, id) || auraPlaying(context, id)) {
      return false;
    }
  } else if (context.moves->at(move).finisher) {
    beginFinisher(context, id);
    return false;
  }
  return !sharedCooldownBlocks(context, id, move);
}

void startQueuedMove(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (!fighter.queuedMove) {
    return;
  }
  const MoveRef move =
      fighter.status.flattened ? context.moves->flattenedShot() : *fighter.queuedMove;
  if (!clearToAttack(context, id, move)) {
    return;
  }
  if (fighter.target && *fighter.target != id) {
    const Fighter& target = context.fighter(*fighter.target);
    if (target.knockedBack) {
      return;
    }
    lookAt(fighter, target.position);
  }
  if (context.moves->at(move).sharedCooldown) {
    sharedCooldownOf(context, id) = context.rules->moves.sharedCooldownFrames;
  }
  if (fighter.status.flattened) {
    beginFlattenedShot(context, id);
  } else {
    beginAttack(context, id);
  }
}

void beginAttack(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (!fighter.queuedMove) {
    return;
  }
  const MoveRef ref = *fighter.queuedMove;
  const BattleMove& move = context.moves->at(ref);
  fighter.lastMove = ref;
  const std::optional<FighterId> aim = aimMove(context, id, move);
  payForMove(context, id, ref, move);
  if (move.range == MoveRange::Self && fighter.buffsLeft != 0) {
    --fighter.buffsLeft;
  }
  fighter.speedReserve =
      std::max(fighter.speedReserve - move.power, context.rules->moves.speedReserveFloor);
  // With the fighter's clips, the attack lasts as long as the move's clip plays
  // (BTL_tickFighterAction waits for animFlag bit 0 to go off).
  const TimingRules& timing = context.rules->timing;
  const std::optional<std::int32_t> clip = moveClipOf(context, fighter, ref);
  const std::int32_t length =
      clip ? clipLength(fighter, *clip).value_or(timing.attackFrames) : timing.attackFrames;
  // A technique whose effect the battle can follow leaves with the attack: the effect starts with
  // it (BTL_setupMoveExecution, BTL_startEFE) and its touch, not the clip's hit frame, decides when
  // it lands. The original has no other hit: a melee move only waits for contact to start
  // (BTL_tickMeleeAttack) and its effect's checks (apply_line_hit for Sonic Jab...) strike.
  const bool followed =
      aim && *aim != id && effectLanding(context, id, *aim, ref, clip).has_value();
  fighter.attack = ActiveAttack{
      .move = ref,
      .target = aim,
      .frame = 0,
      .length = length,
      .releaseFrame = followed ? 0 : std::min(timing.hitFrame, std::max(length - 1, 0)),
      .released = false,
      .followed = followed};
  fighter.pose = Pose::Attacking;
  context.emit({.kind = EventKind::AttackStarted,
                .fighter = id,
                .other = aim,
                .move = ref,
                .amount = 0,
                .status = StatusEffect::None,
                .command = Command::None});
  if (followed) {
    fighter.attack->released = true;
    releaseAttack(context, id);
  }
}

void endAnimation(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  FinisherState& finisher = context.state->finisher;
  if (finisher.fighter == id) {
    if (finisher.auraFrames > 0) {
      return;
    }
    endFinisher(*context.state);
  }
  if (fighter.attack) {
    if (BattleCounters* counters = context.state->countersOf(id)) {
      ++counters->attacks;
    }
    fighter.chasingAttacker = false;
    fighter.coolingDown = true;
    fighter.cooldown = context.rules->pacing.afterAttackFrames;
    addFinisherProgress(context, id,
                        fighter.finisherGoal * context.rules->finisher.perAttack /
                            context.rules->finisher.progressDivisor);
  }
  if (fighter.invulnerableFrames <= 0) {
    if (!fighter.attack) {
      fighter.struck = false;
    }
    if (fighter.blocking) {
      fighter.blocking = false;
      // battle_main.c: BTL_clearBlockedAttacks.
      fighter.blockedAttacks.clear();
    } else {
      fighter.knockedBack = false;
      fighter.attack.reset();
      fighter.planned = false;
    }
  }
  if (!fighter.knockedBack) {
    if (fighter.status.flatFrames == -1) {
      fighter.status.flatFrames = context.rules->status.flattenTransitionFrames;
    }
  } else {
    fighter.disobeyFrames = 0;
    fighter.disobeying = false;
  }
  if (!fighter.attack && !fighter.knockedBack && !fighter.blocking) {
    standIdle(fighter);
  }
}

void faint(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  fighter.struck = true;
  fighter.fainted = true;
  // std_main.c: STD_DISABLE_HITTING = 1 as a match's fighter faints.
  if (context.state->matchClock) {
    context.state->hitsOff = true;
  }
  removeStatusVisuals(context, id);
  // battle_main.c: BTL_faintDigimon.
  resetFlatten(fighter);
  fighter.status.poisoned = false;
  fighter.status.confused = false;
  fighter.status.stunned = false;
  fighter.knockedBack = false;
  fighter.attack.reset();
  fighter.blocking = false;
  fighter.planned = true;
  fighter.moveRange = -1;
  resetAction(fighter);
  fighter.pose = Pose::Fainting;
  fighter.poseFrames = context.rules->timing.faintFrames;
  context.emit({.kind = EventKind::Fainted,
                .fighter = id,
                .other = std::nullopt,
                .move = std::nullopt,
                .amount = 0,
                .status = StatusEffect::None,
                .command = Command::None});
}

void standIdle(Fighter& fighter) {
  fighter.collidedWhileBacking = false;
  fighter.pose = Pose::Standing;
  fighter.poseFrames = 0;
}

void addFinisherProgress(BattleContext& context, FighterId id, std::int32_t amount) {
  Fighter& fighter = context.fighter(id);
  const std::optional<MoveRef> finisher = fighter.moves.at(FinisherSlot);
  if (!finisher || !context.moves->at(*finisher).finisher ||
      fighter.finisherProgress >= fighter.finisherGoal) {
    return;
  }
  fighter.finisherProgress = std::min(fighter.finisherProgress + amount, fighter.finisherGoal);
  if (fighter.finisherProgress == fighter.finisherGoal) {
    context.emit({.kind = EventKind::FinisherReady,
                  .fighter = id,
                  .other = std::nullopt,
                  .move = std::nullopt,
                  .amount = 0,
                  .status = StatusEffect::None,
                  .command = Command::None});
  }
}

} // namespace dwe::game::battle
