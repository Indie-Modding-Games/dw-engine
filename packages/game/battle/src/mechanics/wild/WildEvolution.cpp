#include "mechanics/wild/WildEvolution.hpp"

#include <BattleExtraRules.hpp>
#include <BattleRules.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "core/BattleCore.hpp"
#include "core/BattleNumbers.hpp"
#include "mechanics/status/status.hpp"

namespace dwe::game::battle {

namespace {

const WildEvolutionRules& rulesOf(const BattleContext& context) {
  return context.rules->extras.wildEvolution;
}

const std::optional<Combatant>& formOf(const WildEvolutionState& wild, FighterId id) {
  static const std::optional<Combatant> none;
  return id >= 1 && id - 1 < wild.forms.size() ? wild.forms[id - 1] : none;
}

bool atMost(std::int32_t value, std::int32_t max, std::int32_t percent) {
  return static_cast<std::int64_t>(value) * WideHundred <= static_cast<std::int64_t>(max) * percent;
}

std::int32_t hpLeft(const Fighter& fighter) {
  return fighter.hp - fighter.pendingDamage;
}

bool partnerFit(const BattleContext& context) {
  const Fighter& partner = context.state->partner();
  return !partner.fainted &&
         static_cast<std::int64_t>(hpLeft(partner)) * WideHundred >=
             static_cast<std::int64_t>(partner.stats.maxHp) * rulesOf(context).partnerHpPercent;
}

std::int64_t strengthOf(const Fighter& fighter) {
  const CombatStats& stats = fighter.startStats;
  return static_cast<std::int64_t>(stats.maxHp) * (stats.offense + stats.defense);
}

// The roll's tests: a stage below the partner's, the partner strong and healthy enough, and a form
// no higher than the partner's stage.
bool evolutionEligible(const BattleContext& context, FighterId id, const Combatant& form) {
  const Fighter& partner = context.state->partner();
  const Fighter& enemy = context.fighter(id);
  const std::int32_t partnerLevel = partner.combatant.level;
  return enemy.combatant.level > 0 && enemy.combatant.level < partnerLevel &&
         form.level <= partnerLevel &&
         strengthOf(partner) * WideHundred >=
             strengthOf(enemy) * rulesOf(context).strengthPercent &&
         partnerFit(context);
}

void roll(BattleContext& context, WildEvolutionState& wild, FighterId id) {
  const std::optional<Combatant>& form = formOf(wild, id);
  if (!form || !evolutionEligible(context, id, *form)) {
    return;
  }
  const WildEvolutionRules& rules = rulesOf(context);
  const std::int32_t gap =
      context.state->partner().combatant.level - context.fighter(id).combatant.level;
  const std::int32_t chance = gap >= rules.farStages ? rules.chanceFar : rules.chance;
  if (context.random->below(static_cast<std::int32_t>(WideHundred)) < chance) {
    wild.pending = id;
    wild.waitFrames = 0;
  }
}

void hold(WildEvolutionState& wild, Fighter& fighter) {
  const std::int32_t past = fighter.pendingDamage - (fighter.hp - 1);
  if (past > 0) {
    wild.heldDamage += past;
    fighter.pendingDamage -= past;
  }
}

void markLowHpBattle(BattleContext& context, WildEvolutionState& wild) {
  const WildEvolutionRules& rules = rulesOf(context);
  if (context.random->below(static_cast<std::int32_t>(WideHundred)) >= rules.lowHpChance) {
    return;
  }
  const std::int32_t partnerLevel = context.state->partner().combatant.level;
  std::vector<FighterId> candidates;
  for (FighterId id = 1; id <= context.state->enemyCount(); ++id) {
    const Fighter& enemy = context.fighter(id);
    const std::optional<Combatant>& form = formOf(wild, id);
    if (form && !enemy.fainted && !enemy.defeated() && enemy.combatant.level > 0 &&
        enemy.combatant.level <= partnerLevel && form->level <= partnerLevel + 1) {
      candidates.push_back(id);
    }
  }
  if (!candidates.empty()) {
    wild.marked = candidates.at(static_cast<std::size_t>(
        context.random->below(static_cast<std::int32_t>(candidates.size()))));
  }
}

bool calm(const BattleContext& context, const Fighter& subject) {
  const BattleState& state = *context.state;
  if (state.frozenByFinisher() || state.thrownItem || state.fleeFrames || !state.inFlight.empty() ||
      subject.fainted || subject.status.flattened) {
    return false;
  }
  if (std::ranges::any_of(state.flattenedShots,
                          [](const auto& shot) { return shot.has_value(); })) {
    return false;
  }
  return std::ranges::none_of(state.fighters, [](const Fighter& fighter) {
    return fighter.attack.has_value() || fighter.blocking || fighter.knockedBack ||
           fighter.pendingDamage != 0 || fighter.pose == Pose::Charging;
  });
}

// The change failed: the held damage comes off and the enemy falls as it would have.
void dropPending(BattleContext& context, WildEvolutionState& wild) {
  if (wild.pending) {
    Fighter& fighter = context.fighter(*wild.pending);
    fighter.pendingDamage =
        std::min(fighter.pendingDamage + wild.heldDamage, context.rules->limits.pendingDamageCap);
  }
  wild.heldDamage = 0;
  wild.pending.reset();
  wild.waitFrames = 0;
}

void startFreeze(BattleContext& context, WildEvolutionState& wild, FighterId id) {
  const WildEvolutionRules& rules = rulesOf(context);
  FinisherState& finisher = context.state->finisher;
  finisher.fighter = WildEvolutionFreezer;
  finisher.auraFrames = 0;
  finisher.charging = false;
  if (context.visuals != nullptr) {
    wild.auraSlot = context.visuals->addFinisherAura(id, rules.freezeFrames, AuraTint::Green);
    finisher.auraSlot = wild.auraSlot;
  }
  wild.freezeFrame = 0;
  context.emit({.kind = EventKind::WildEvolutionStarted,
                .fighter = id,
                .other = std::nullopt,
                .move = std::nullopt,
                .amount = rules.freezeFrames,
                .status = StatusEffect::None,
                .command = Command::None});
}

void evolve(BattleContext& context, WildEvolutionState& wild, FighterId id) {
  const std::optional<Combatant>& form = formOf(wild, id);
  Fighter& old = context.fighter(id);
  if (!form || old.fainted) {
    dropPending(context, wild);
    return;
  }
  Combatant next = *form;
  next.bits = static_cast<std::int32_t>(static_cast<std::int64_t>(old.combatant.bits) *
                                        rulesOf(context).bitsPercent / WideHundred);
  auto made = enemyFighterOf(next, *context.rules, *context.moves, context.state->scripted);
  if (!made) {
    dropPending(context, wild);
    return;
  }
  removeStatusVisuals(context, id);
  Fighter& fighter = old;
  const std::string from = fighter.combatant.species;
  const bool protectedFromStatus = fighter.status.protectedFromStatus;
  Fighter changed = std::move(*made);
  changed.position = fighter.position;
  changed.facing = fighter.facing;
  changed.target = fighter.target;
  changed.clips = fighter.clips;
  changed.shown = fighter.shown;
  changed.hpBarFrames = fighter.hpBarFrames;
  changed.startStats = next.stats;
  changed.hp = std::max<std::int32_t>(
      1, static_cast<std::int32_t>(static_cast<std::int64_t>(changed.stats.maxHp) *
                                   rulesOf(context).hpPercent / WideHundred));
  changed.mp = changed.stats.maxMp;
  changed.status = {};
  changed.status.protectedFromStatus = protectedFromStatus;
  fighter = std::move(changed);
  wild.evolved = std::pair{from, fighter.combatant.species};
  wild.heldDamage = 0;
  wild.pending.reset();
  wild.done = true;
  context.emit({.kind = EventKind::WildEvolved,
                .fighter = id,
                .other = std::nullopt,
                .move = std::nullopt,
                .amount = 0,
                .status = StatusEffect::None,
                .command = Command::None});
}

void endFreeze(BattleContext& context, WildEvolutionState& wild) {
  FinisherState& finisher = context.state->finisher;
  if (finisher.fighter == WildEvolutionFreezer) {
    finisher.fighter.reset();
  }
  if (wild.auraSlot && context.visuals != nullptr) {
    context.visuals->removeFinisherAura(*wild.auraSlot);
  }
  if (finisher.auraSlot == wild.auraSlot) {
    finisher.auraSlot.reset();
  }
  wild.auraSlot.reset();
  wild.freezeFrame.reset();
}

} // namespace

void guardWildEvolution(BattleContext& context, FighterId id) {
  if (!context.state->wildEvolution || id == PartnerId || context.state->isPlayerSide(id)) {
    return;
  }
  WildEvolutionState& wild = *context.state->wildEvolution;
  Fighter& fighter = context.fighter(id);
  if (wild.done || fighter.fainted) {
    return;
  }
  const WildEvolutionRules& rules = rulesOf(context);
  if (!wild.pending && !wild.freezeFrame) {
    const std::size_t place = id - 1;
    if (place < wild.rolled.size() && !wild.rolled[place] &&
        atMost(hpLeft(fighter), fighter.stats.maxHp, rules.rollHpPercent)) {
      wild.rolled[place] = true;
      if (wild.marked != id) {
        roll(context, wild, id);
      }
    }
    if (!wild.pending && wild.marked == id &&
        atMost(hpLeft(fighter), fighter.stats.maxHp, rules.lowHpThreshold)) {
      wild.marked.reset();
      if (partnerFit(context)) {
        wild.pending = id;
        wild.waitFrames = 0;
      }
    }
  }
  if (wild.pending == id) {
    hold(wild, fighter);
  }
}

void tickWildEvolution(BattleContext& context) {
  if (!context.state->wildEvolution) {
    return;
  }
  WildEvolutionState& wild = *context.state->wildEvolution;
  if (!wild.started) {
    wild.started = true;
    markLowHpBattle(context, wild);
  }
  const WildEvolutionRules& rules = rulesOf(context);
  if (wild.freezeFrame) {
    const std::int32_t frame = ++*wild.freezeFrame;
    if (frame == rules.changeFrame && wild.pending) {
      evolve(context, wild, *wild.pending);
    }
    if (frame >= rules.freezeFrames) {
      endFreeze(context, wild);
    }
    return;
  }
  if (!wild.pending) {
    return;
  }
  const Fighter& subject = context.fighter(*wild.pending);
  if (subject.fainted || subject.hp <= 0) {
    dropPending(context, wild);
    return;
  }
  if (calm(context, subject)) {
    if (!partnerFit(context)) {
      dropPending(context, wild);
      return;
    }
    startFreeze(context, wild, *wild.pending);
    return;
  }
  if (++wild.waitFrames > rules.waitFrames) {
    dropPending(context, wild);
  }
}

} // namespace dwe::game::battle
