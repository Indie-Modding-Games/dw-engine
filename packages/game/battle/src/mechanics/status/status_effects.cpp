#include <Traits.hpp>

#include <algorithm>
#include <cstdint>

#include "core/BattleNumbers.hpp"
#include "mechanics/actions/actions.hpp"
#include "mechanics/attacks/attacks.hpp"
#include "mechanics/decisions/decisions.hpp"
#include "mechanics/status/status.hpp"

namespace dwe::game::battle {

namespace {

using Visual = StatusVisuals::Kind;

// battle_main.c: BTL_addStatusEffectVisual, BTL_removeStatusEffectVisual.
void showVisual(BattleContext& context, FighterId id, Visual kind) {
  if (context.visuals != nullptr) {
    context.visuals->show(context.visualRolls(), id, kind, context.fighter(id).status.stunFrames);
  }
}

void hideVisual(BattleContext& context, FighterId id, Visual kind) {
  if (context.visuals != nullptr) {
    context.visuals->hide(id, kind);
  }
}

// Not flattened, nor about to be or getting up (FIGHTER_FLAG_FLATTENED and flatTimer 0): the
// fighter shows its other statuses.
bool upright(const StatusState& status) {
  return !status.flattened && status.flatFrames == 0;
}

std::int32_t rollBetween(ruleset::Random& random, std::int32_t min, std::int32_t max) {
  return random.below(max - min + 1) + min;
}

// battle_main.c: BTL_clearConfusion; std_main.c: STD_updateFighterStatusVisuals, the tournament's
// copy, turns the fighter back to the other one.
void clearConfusion(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  resetAction(fighter);
  if (context.state->matchClock) {
    setTarget(context, id, id == PartnerId ? FighterId{1} : PartnerId);
  } else {
    selectTarget(context, id, fighter.target, false);
  }
  fighter.status.confused = false;
  fighter.status.confusionFrames = 0;
  if (!fighter.status.stunned && upright(fighter.status)) {
    fighter.planned = false;
    hideVisual(context, id, Visual::Confusion);
    if (fighter.status.poisoned) {
      showVisual(context, id, Visual::Poison);
    }
  }
  context.emit({.kind = EventKind::StatusCleared,
                .fighter = id,
                .other = std::nullopt,
                .move = std::nullopt,
                .amount = 0,
                .status = StatusEffect::Confusion,
                .command = Command::None});
}

// battle_main.c: BTL_clearStun.
void clearStun(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  resetAction(fighter);
  fighter.status.stunned = false;
  fighter.status.stunFrames = 0;
  if (upright(fighter.status)) {
    fighter.planned = false;
    standIdle(fighter);
    hideVisual(context, id, Visual::Stun);
    if (fighter.status.confused) {
      showVisual(context, id, Visual::Confusion);
    }
    if (fighter.status.poisoned) {
      showVisual(context, id, Visual::Poison);
    }
  }
  context.emit({.kind = EventKind::StatusCleared,
                .fighter = id,
                .other = std::nullopt,
                .move = std::nullopt,
                .amount = 0,
                .status = StatusEffect::Stun,
                .command = Command::None});
}

void clearPoison(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  fighter.status.poisoned = false;
  fighter.status.poisonFrames = 0;
  if (!fighter.status.confused && !fighter.status.stunned && upright(fighter.status)) {
    hideVisual(context, id, Visual::Poison);
  }
  context.emit({.kind = EventKind::StatusCleared,
                .fighter = id,
                .other = std::nullopt,
                .move = std::nullopt,
                .amount = 0,
                .status = StatusEffect::Poison,
                .command = Command::None});
}

void tickPoison(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (!context.state->frozenByFinisher()) {
    --fighter.status.poisonFrames;
  }
  if (fighter.status.poisonFrames != 0) {
    return;
  }
  const StatusRules& rules = context.rules->status;
  fighter.status.poisonFrames = rules.poisonEveryFrames;
  const std::int32_t damage =
      fighter.stats.maxHp *
      rollBetween(*context.random, rules.poisonMinPercent, rules.poisonMaxPercent) / Hundred;
  addPendingDamage(context, id, damage);
  context.emit({.kind = EventKind::PoisonDamage,
                .fighter = id,
                .other = std::nullopt,
                .move = std::nullopt,
                .amount = damage,
                .status = StatusEffect::None,
                .command = Command::None});
}

// A stun or flatten's frames on a fighter, as its traits' status_duration_percent leaves them.
std::int32_t lastingFor(const Fighter& fighter, std::int32_t frames) {
  return std::max(ruleset::withPercent(frames, fighter.combatant.traits.statusDurationPercent), 1);
}

bool immune(const Fighter& fighter, StatusEffect effect) {
  const ruleset::StatusImmunity& immunity = fighter.combatant.traits.statusImmunity;
  switch (effect) {
  case StatusEffect::Poison:
    return immunity.poison;
  case StatusEffect::Confusion:
    return immunity.confusion;
  case StatusEffect::Stun:
    return immunity.stun;
  case StatusEffect::Flatten:
    return immunity.flatten;
  case StatusEffect::None:
    break;
  }
  return false;
}

// A move's status chance, as the attacker's traits leave it (poison stays).
std::int32_t statusChanceOf(const BattleContext& context, const BattleMove& move,
                            std::optional<FighterId> attacker) {
  if (!attacker || move.status == StatusEffect::Poison || !traitsChange(move)) {
    return move.statusChance;
  }
  return ruleset::withPercent(move.statusChance,
                              context.fighter(*attacker).combatant.traits.statusChancePercent);
}

// The squashFighter (moveRange -1 and the struck flag) at the start and the end of being flattened.
void squashFighter(Fighter& fighter) {
  fighter.pose = Pose::Squashed;
  fighter.moveRange = -1;
  fighter.planned = true;
  fighter.struck = true;
}

// battle_main.c: BTL_tickStatusEffects, the flatten part: hit, squash, flattened, squash back,
// recovered.
void tickFlatten(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  StatusState& status = fighter.status;
  if (status.flatFrames <= 0) {
    return;
  }
  const StatusRules& rules = context.rules->status;
  if (!context.state->frozenByFinisher() || status.flatFrames <= rules.flattenTransitionFrames) {
    --status.flatFrames;
  }
  const std::int32_t squashAt = rules.flattenTransitionFrames - 1;
  if (status.flattened) {
    if (status.flatFrames == squashAt) {
      if (fighter.knockedBack || fighter.attack) {
        ++status.flatFrames;
      } else {
        squashFighter(fighter);
      }
    } else if (status.flatFrames == 0) {
      status.flattened = false;
      fighter.planned = false;
      fighter.struck = false;
      fighter.moveRange = 0;
      if (status.stunned) {
        showVisual(context, id, Visual::Stun);
      }
      if (status.confused) {
        showVisual(context, id, Visual::Confusion);
      }
      if (status.poisoned) {
        showVisual(context, id, Visual::Poison);
      }
      resetAction(fighter);
      standIdle(fighter);
      context.emit({.kind = EventKind::StatusCleared,
                    .fighter = id,
                    .other = std::nullopt,
                    .move = std::nullopt,
                    .amount = 0,
                    .status = StatusEffect::Flatten,
                    .command = Command::None});
    }
    return;
  }
  if (status.flatFrames == squashAt) {
    squashFighter(fighter);
  } else if (status.flatFrames == 0) {
    status.flattened = true;
    status.flatFrames = lastingFor(
        fighter, rollBetween(*context.random, rules.flattenMinFrames, rules.flattenMaxFrames));
    fighter.struck = false;
    fighter.planned = false;
    standIdle(fighter);
  }
}

// BTL_addPoisonStatusVisual: under no other status.
bool inflictPoison(BattleContext& context, FighterId id) {
  StatusState& status = context.fighter(id).status;
  if (status.poisoned) {
    return false;
  }
  status.poisoned = true;
  status.poisonFrames = context.rules->status.poisonEveryFrames;
  if (!status.confused && !status.stunned && upright(status)) {
    showVisual(context, id, Visual::Poison);
  }
  return true;
}

// BTL_addConfusionStatusVisual: over the poison's, under the stun's.
bool inflictConfusion(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  StatusState& status = fighter.status;
  if (status.confused) {
    return false;
  }
  const StatusRules& rules = context.rules->status;
  status.confused = true;
  status.confusionFrames =
      rollBetween(*context.random, rules.confusionMinFrames, rules.confusionMaxFrames);
  if (!status.stunned && upright(status)) {
    if (status.poisoned) {
      hideVisual(context, id, Visual::Poison);
    }
    showVisual(context, id, Visual::Confusion);
  }
  resetAction(fighter);
  return true;
}

// BTL_addStunStatusVisual: over the others.
bool inflictStun(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  StatusState& status = fighter.status;
  if (status.stunned) {
    return false;
  }
  const StatusRules& rules = context.rules->status;
  status.stunned = true;
  status.stunFrames =
      lastingFor(fighter, rollBetween(*context.random, rules.stunMinFrames, rules.stunMaxFrames));
  if (upright(status)) {
    if (status.confused) {
      hideVisual(context, id, Visual::Confusion);
    }
    if (status.poisoned) {
      hideVisual(context, id, Visual::Poison);
    }
    showVisual(context, id, Visual::Stun);
  }
  resetAction(fighter);
  return true;
}

bool inflictFlatten(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (fighter.status.flattened) {
    return false;
  }
  fighter.status.flatFrames = -1;
  removeStatusVisuals(context, id);
  resetAction(fighter);
  return true;
}

bool inflict(BattleContext& context, FighterId id, StatusEffect effect) {
  switch (effect) {
  case StatusEffect::Poison:
    return inflictPoison(context, id);
  case StatusEffect::Confusion:
    return inflictConfusion(context, id);
  case StatusEffect::Stun:
    return inflictStun(context, id);
  case StatusEffect::Flatten:
    return inflictFlatten(context, id);
  case StatusEffect::None:
    break;
  }
  return false;
}

} // namespace

void applyMoveStatus(BattleContext& context, FighterId id, MoveRef move,
                     std::optional<FighterId> attacker) {
  const Fighter& fighter = context.fighter(id);
  const BattleMove& data = context.moves->at(move);
  if (fighter.status.protectedFromStatus || data.statusChance == 0) {
    return;
  }
  if (context.random->below(Hundred) >= statusChanceOf(context, data, attacker) ||
      immune(fighter, data.status)) {
    return;
  }
  if (inflict(context, id, data.status)) {
    context.emit({.kind = EventKind::StatusApplied,
                  .fighter = id,
                  .other = std::nullopt,
                  .move = move,
                  .amount = 0,
                  .status = data.status,
                  .command = Command::None});
  }
  if (BattleCounters* counters = context.state->countersOf(id)) {
    ++counters->statusesTaken;
  }
}

// battle_main.c: BTL_tickStatusEffects; a tournament match runs the same (std_main.c:
// STD_applyMoveResult, its copy).
void tickStatusEffects(BattleContext& context) {
  BattleState& state = *context.state;
  for (FighterId id = 0; id < state.fighters.size(); ++id) {
    Fighter& fighter = state.fighters[id];
    if (fighter.fainted) {
      continue;
    }
    if (fighter.status.poisoned) {
      tickPoison(context, id);
    }
    if (fighter.status.confused) {
      if (!state.frozenByFinisher() && fighter.status.confusionFrames != 0) {
        --fighter.status.confusionFrames;
      }
      if (fighter.status.confusionFrames == 0 && !fighter.attack) {
        clearConfusion(context, id);
      }
    }
    if (fighter.status.stunned) {
      if (!state.frozenByFinisher()) {
        --fighter.status.stunFrames;
      }
      if (fighter.status.stunFrames == 0) {
        clearStun(context, id);
      }
    }
    tickFlatten(context, id);
  }
}

void removeFinisherAura(BattleContext& context) {
  const std::optional<std::size_t> slot = context.state->finisher.auraSlot;
  if (slot && context.visuals != nullptr) {
    context.visuals->removeFinisherAura(*slot);
  }
}

void removeStatusVisuals(BattleContext& context, FighterId id) {
  const StatusState& status = context.fighter(id).status;
  if (status.stunned) {
    hideVisual(context, id, Visual::Stun);
  }
  if (status.confused) {
    hideVisual(context, id, Visual::Confusion);
  }
  if (status.poisoned) {
    hideVisual(context, id, Visual::Poison);
  }
}

void cureStatus(BattleContext& context, FighterId id) {
  Fighter& fighter = context.fighter(id);
  if (fighter.status.poisoned) {
    clearPoison(context, id);
  }
  if (fighter.status.confused) {
    clearConfusion(context, id);
  }
  if (fighter.status.stunned) {
    clearStun(context, id);
  }
  // battle_main.c: BTL_healFlatten: the flattening skips to its recovery.
  StatusState& status = fighter.status;
  const std::int32_t transition = context.rules->status.flattenTransitionFrames;
  status.flatFrames = std::min(status.flatFrames, transition);
  if (status.flatFrames != 0 && !status.flattened) {
    status.flattened = true;
    status.flatFrames = transition;
  }
}

void resetFlatten(Fighter& fighter) {
  fighter.status.flattened = false;
  fighter.status.flatFrames = 0;
}

} // namespace dwe::game::battle
