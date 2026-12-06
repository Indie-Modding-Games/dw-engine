#include <CoreLog.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/battle_system.hpp"
#include "mechanics/animation/animation.hpp"
#include "mechanics/attacks/attacks.hpp"
#include "mechanics/movement/movement.hpp"
#include "mechanics/status/status.hpp"

namespace dwe::game::battle {

namespace {

constexpr std::int32_t Hundred = 100;
// The original's hit spark (HitParticles) lives the technique's invulnerable frames + 0x10 and
// takes the technique's `special` as its colour (BTL_startHitAnimation).
constexpr std::int32_t HitSparkFrames = 0x10;

} // namespace

// battle_main.c: BTL_applyBuffMove, BTL_buffStats: a support move raises the caster's stats, up to
// the cap, and shows each raise over the caster (addEntityText(entity, slot, 0xb, value, icon)):
// the raise as the percentage gives it, before the cap, for each stat the move raises at all.
void applyBuff(BattleContext& context, FighterId id, MoveRef move) {
  Fighter& fighter = context.fighter(id);
  const std::optional<BuffPercents>& percents = context.moves->at(move).buff;
  if (!percents) {
    return;
  }
  const BuffPercents& buff = *percents;
  const std::int32_t cap = context.rules->limits.statCap;
  const auto raise = [&context, id, cap](std::int32_t& stat, std::int32_t percent,
                                         EventKind shown) {
    if (percent == 0) {
      return;
    }
    const std::int32_t gain = stat * percent / Hundred;
    stat = std::max(stat, std::min(stat + gain, cap));
    context.emit({.kind = shown,
                  .fighter = id,
                  .other = std::nullopt,
                  .move = std::nullopt,
                  .amount = gain,
                  .status = StatusEffect::None,
                  .command = Command::None});
  };
  raise(fighter.stats.offense, buff.offense, EventKind::OffenseRaised);
  raise(fighter.stats.defense, buff.defense, EventKind::DefenseRaised);
  raise(fighter.stats.speed, buff.speed, EventKind::SpeedRaised);
  fighter.struck = false;
  context.emit({.kind = EventKind::Buffed,
                .fighter = id,
                .other = std::nullopt,
                .move = move,
                .amount = 0,
                .status = StatusEffect::None,
                .command = Command::None});
}

void addPendingDamage(BattleContext& context, Fighter& fighter, std::int32_t damage) {
  fighter.pendingDamage =
      std::min(fighter.pendingDamage + damage, context.rules->limits.pendingDamageCap);
}

// The finisher of a fighter that gets hit during its aura is lost (battle_main.c:
// BTL_tickAttackHits).
void cancelFinisherOf(BattleContext& context, FighterId id) {
  FinisherState& finisher = context.state->finisher;
  if (finisher.fighter == id) {
    finisher.fighter.reset();
    finisher.auraFrames = 0;
    finisher.charging = false;
    removeFinisherAura(context);
  }
}

// battle_main.c: BTL_removeMoveEffect, which BTL_tickAttackHits calls on each fighter an attack
// reaches, stops only the sub-effect of the fighter's technique that BTL_startEFE returned: what of
// it that sub-effect would still bring to a fighter reaches no one, but a part it already spawned
// (a fireball on its way) runs on and lands. The effects run after this in the frame, so the
// spawn of the frame the age counts last is already done.
bool stopOwnTechnique(BattleContext& context, FighterId id) {
  const auto committed = [](const AttackInFlight& flying) {
    return flying.committed && flying.age && *flying.age > *flying.committed;
  };
  std::erase_if(context.state->inFlight, [id, &committed](const AttackInFlight& flying) {
    return flying.attacker == id && !committed(flying);
  });
  return std::ranges::any_of(context.state->inFlight,
                             [id](const AttackInFlight& flying) { return flying.attacker == id; });
}

bool counteringAttacker(const BattleContext& context, const Fighter& fighter, FighterId attacker) {
  return fighter.attack && context.moves->at(fighter.attack->move).counter &&
         fighter.target == attacker;
}

// Where the attack's effect hit the defender (addAttackObject's position): its own point, or for a
// check that hit the body (no point) the defender's body at its radius toward the source
// (BTL_calculateAttackHitPosition): the attacker where it stands now for a followed effect, its
// place at the release otherwise.
Point hitPointOf(const BattleContext& context, const AttackInFlight& attack) {
  if (attack.hitPoint) {
    return *attack.hitPoint;
  }
  const Point source = attack.age ? context.fighter(attack.attacker).position : attack.origin;
  const Fighter& defender = context.fighter(attack.defender);
  return bodyPointToward(defender.position, source, defender.combatant.radius);
}

// Where the spark of an attack bursts (the attack object's position): where its effect touched,
// else the defender's body toward the attacker at half its height (an assumption).
HitParticles::Vec3 sparkPointOf(const BattleContext& context, const AttackInFlight& attack) {
  if (attack.touch) {
    return *attack.touch;
  }
  const Point at = hitPointOf(context, attack);
  return {at.x, -(context.fighter(attack.defender).combatant.height >> 1), -at.z};
}

void landHit(BattleContext& context, const AttackInFlight& attack, std::int32_t damage) {
  const FighterId id = attack.defender;
  Fighter& fighter = context.fighter(id);
  const BattleMove& move = context.moves->at(attack.move);
  // BTL_handleHitReaction: the spark of the hit, unless the fighter is flattened.
  if (context.particles != nullptr && !fighter.status.flattened) {
    const HitParticles::Vec3 spark = sparkPointOf(context, attack);
    core::logDebug("[port:battle] BTL_startHitAnimation (battle_main.c:2075): spark {} at ({}, {}, "
                   "{})",
                   move.special, spark[0], spark[1], spark[2]);
    context.particles->spawn(context.particleRolls(), HitParticles::Spark::Hit, move.special, spark,
                             id, move.iframes + HitSparkFrames);
  }
  context.state->counters.anyoneHit = true;
  BattleCounters* counters = context.state->countersOf(id);
  if (counters != nullptr) {
    counters->partnerHit = true;
  }
  if (counters != nullptr && fighter.stats.maxHp > 0 &&
      damage * Hundred / fighter.stats.maxHp >= context.rules->hit.bigHitPercent) {
    ++counters->bigHits;
  }
  addPendingDamage(context, fighter, damage);
  fighter.knockedBack = true;
  const Point hitPoint = hitPointOf(context, attack);
  fighter.hitFromBehind = turnForHit(fighter, hitPoint);
  core::logDebug("[port:battle] BTL_handleHitReaction (battle_main.c:3093): fighter {} at ({}, {}) "
                 "turns to ({}, {}){}",
                 id, fighter.position.x, fighter.position.z, hitPoint.x, hitPoint.z,
                 fighter.hitFromBehind ? " from behind" : "");
  fighter.struck = true;
  fighter.pose = Pose::HitReaction;
  fighter.poseFrames = context.rules->timing.hitReactionFrames;
  fighter.invulnerableFrames = move.iframes;
  context.emit({.kind = EventKind::AttackHit,
                .fighter = id,
                .other = attack.attacker,
                .move = attack.move,
                .amount = damage,
                .status = StatusEffect::None,
                .command = Command::None});
  applyMoveStatus(context, id, attack.move);
}

} // namespace dwe::game::battle
