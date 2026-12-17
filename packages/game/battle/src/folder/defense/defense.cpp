#include "folder/defense/defense.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>

#include "core/BattleNumbers.hpp"
#include "folder/BattleFormulas.hpp"
#include "folder/fighters.hpp"
#include "mechanics/actions/actions.hpp"
#include "mechanics/attacks/attacks.hpp"
#include "mechanics/decisions/decisions.hpp"
#include "mechanics/movement/movement.hpp"
#include "rules/BattleEnemyDifficulty.hpp"

namespace dwe::game::battle {

namespace {

void emitFor(const BattleContext& context, EventKind kind, FighterId id, std::int32_t amount) {
  context.emit({.kind = kind,
                .fighter = id,
                .other = std::nullopt,
                .move = std::nullopt,
                .amount = amount,
                .status = StatusEffect::None,
                .command = Command::None});
}

// §6.2, §3.8: the damage of `attack`, covered or not, with the partner's difficulty share as in
// Classic.
std::int32_t defendedDamageOf(BattleContext& context, const AttackInFlight& attack, bool covered) {
  const FolderRules& rules = folderRules(context);
  const BattleState& state = *context.state;
  const Fighter& attacker = context.fighter(attack.attacker);
  const Fighter& defender = context.fighter(attack.defender);
  const BattleMove& move = context.moves->at(attack.move);
  const FighterStats offense = folderStats(context, attack.attacker);
  const FighterStats defense = folderStats(context, attack.defender);
  const std::int32_t modifiers =
      folder::elementPercent(rules, move.special, attacker.combatant.specials,
                             defender.combatant.specials) +
      folder::typePercent(rules, attacker.combatant.type, defender.combatant.type) +
      weatherDamageRise(context, attack);
  const EnemyDifficultyRules& difficulty = context.rules->enemyDifficulty;
  const bool enemyHit = !state.versus() && !state.isPlayerSide(attack.attacker);
  const std::int32_t power = enemyHit && move.finisher
                                 ? enemyFinisherPower(difficulty, move.power, state.scripted)
                                 : move.power;
  const auto against = [&](std::int32_t defenseValue) {
    return folder::damage(rules, {.power = power,
                                  .attack = offense.offense,
                                  .modifierPercent = modifiers,
                                  .defense = defenseValue,
                                  .covered = covered});
  };
  std::int32_t damage = against(defense.defense);
  if (enemyHit && !covered && state.isPlayerSide(attack.defender)) {
    damage = withDamageFloor(damage, against(0),
                             damageFloorPercent(difficulty, attacker.startStats, state.scripted));
  }
  damage = std::max(damage * rules.damage.damagePercent / Hundred, covered ? 0 : 1);
  const DamageRules& classic = context.rules->damage;
  if (move.finisher && state.commanded(attack.attacker) &&
      state.finisher.charge > classic.finisherChargeDivisor) {
    damage = damage * state.finisher.charge / classic.finisherChargeDivisor;
  }
  const std::int32_t percent = state.isPlayerSide(attack.attacker)   ? classic.partnerDealtPercent
                               : state.isPlayerSide(attack.defender) ? classic.partnerTakenPercent
                                                                     : Hundred;
  if (percent != Hundred) {
    damage = std::max(damage * percent / Hundred, covered ? 0 : 1);
  }
  return std::min(damage, classic.max);
}

// The damage fills the defender's bar; full, its defense breaks (§2.9).
void fillDefenseBar(BattleContext& context, FighterId id, std::int32_t damage) {
  const FolderRules& rules = folderRules(context);
  FolderFighter& own = folderFighter(context, id);
  own.restFrames = 0;
  const std::int32_t capacity = folder::barCapacity(rules, folderStats(context, id).defense);
  own.defenseBar = std::min(own.defenseBar + damage, capacity);
  if (own.broken() || own.defenseBar < capacity) {
    return;
  }
  const FighterStats& base = context.fighter(id).stats;
  own.brokenFrames = std::max(folder::breakFrames(rules, base.speed, base.defense), 1);
  own.brokenLength = own.brokenFrames;
  emitFor(context, EventKind::DefenseBroken, id, own.brokenFrames);
}

// A covered hit: the defender takes the reduced damage behind its guard, as a block shows. One that
// is performing its technique keeps it and only takes the damage.
void coverHit(BattleContext& context, const AttackInFlight& attack, std::int32_t damage) {
  const FighterId id = attack.defender;
  Fighter& fighter = context.fighter(id);
  if (registerBlockedAttack(context, attack) && context.particles != nullptr) {
    context.particles->spawn(context.particleRolls(), HitParticles::Spark::Block, BlockSparkKind,
                             sparkPointOf(context, attack), id, BlockSparkFrames);
  }
  addPendingDamage(context, id, damage);
  if (BattleCounters* counters = context.state->countersOf(id)) {
    ++counters->blocks;
  }
  const FinisherRules& finisher = context.rules->finisher;
  addFinisherProgress(context, id,
                      fighter.finisherGoal * finisher.perBlock / finisher.progressDivisor);
  if (!fighter.attack) {
    lookAt(fighter, hitPointOf(context, attack));
    fighter.blocking = true;
    fighter.pose = Pose::Blocking;
    fighter.poseFrames = context.rules->timing.blockAnimationFrames;
    fighter.invulnerableFrames = context.rules->hit.blockFrames;
  }
  fighter.struck = false;
  context.emit({.kind = EventKind::AttackBlocked,
                .fighter = id,
                .other = attack.attacker,
                .move = attack.move,
                .amount = damage,
                .status = StatusEffect::None,
                .command = Command::None});
}

} // namespace

void handleFolderAttack(BattleContext& context, const AttackInFlight& attack) {
  const FighterId id = attack.defender;
  Fighter& fighter = context.fighter(id);
  if (counteringAttacker(context, fighter, attack.attacker)) {
    fighter.struck = false;
    return;
  }
  if (supports(context.moves->at(attack.move))) {
    applyBuff(context, id, attack.move);
    return;
  }
  const FolderFighter& own = folderFighter(context, id);
  const BattleState& state = *context.state;
  // §2.9: Guard always covers; any other stance covers with DEF's chance, plus the bonus for the
  // attacker's distance (§7.4). A broken defense never does.
  const FolderRules& rules = folderRules(context);
  const bool guarding = state.commanded(id) && own.stance == Stance::Guard;
  const std::int32_t chance =
      folder::coverPercent(rules, folderStats(context, id).defense) +
      folder::coverDistanceBonus(rules,
                                 integerSqrt(distanceSquared(attack.origin, fighter.position)));
  const bool covered = !own.broken() && (guarding || context.random->below(Hundred) < chance);
  const std::int32_t damage = defendedDamageOf(context, attack, covered);
  if (!covered || !fighter.attack) {
    // A finisher cut during its aura or before its hit leaves keeps its gauge, so the order
    // retries it.
    const bool finisherCut = fighter.attack ? context.moves->at(fighter.attack->move).finisher &&
                                                  !fighter.attack->released
                                            : state.finisher.fighter == id;
    if (finisherCut && state.commanded(id)) {
      fighter.finisherProgress = fighter.finisherGoal;
    }
    if (stopOwnTechnique(context, id) && fighter.attack) {
      folderFighter(context, id).committed = true;
    }
    fighter.knockedBack = false;
    fighter.blocking = false;
    fighter.attack.reset();
    fighter.planned = false;
    cancelFinisherOf(context, id);
  }
  // §2.4, §11.3: a commanded fighter keeps the target its trainer gave it; an enemy may turn to
  // whoever hit it, as in the original, but never to an ally whose friendly fire caught it (§2.8).
  if (!state.commanded(id) && state.isPlayerSide(id) != state.isPlayerSide(attack.attacker)) {
    selectTarget(context, id, attack.attacker, true);
  }
  fillDefenseBar(context, id, damage);
  if (covered) {
    coverHit(context, attack, damage);
  } else {
    landHit(context, attack, damage);
  }
}

void tickDefense(BattleContext& context, FighterId id) {
  const FolderRules& rules = folderRules(context);
  FolderFighter& own = folderFighter(context, id);
  Fighter& fighter = context.fighter(id);
  if (own.notice && --own.notice->frames <= 0) {
    own.notice.reset();
  }
  if (own.stanceDelayFrames > 0 && --own.stanceDelayFrames == 0) {
    own.stanceDelayLength = 0;
  }
  if (own.broken() && --own.brokenFrames == 0) {
    own.brokenLength = 0;
    emitFor(context, EventKind::DefenseRestored, id, 0);
  }
  const FighterStats now = folderStats(context, id);
  const std::int32_t capacity = folder::barCapacity(rules, now.defense);
  own.defenseBar = std::min(own.defenseBar, capacity);
  if (own.broken() || own.restFrames >= rules.bar.restFrames) {
    const std::int32_t drain =
        folder::barDrain(rules, capacity, fighter.stats.speed, fighter.stats.defense);
    own.defenseBar = std::max(own.defenseBar - drain, 0);
  } else {
    ++own.restFrames;
  }
  fighter.moveScalePercent = folder::movementPercent(rules, now.speed);
}

} // namespace dwe::game::battle
