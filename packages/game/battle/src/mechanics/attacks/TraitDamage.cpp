#include <Traits.hpp>

#include <algorithm>
#include <cstdint>

#include "mechanics/attacks/attacks.hpp"

namespace dwe::game::battle {

namespace {

constexpr std::int32_t Hundred = 100;

std::int32_t rangeRise(const ruleset::TraitEffects& traits, MoveRange range) {
  switch (range) {
  case MoveRange::Melee:
    return traits.meleeDamagePercent;
  case MoveRange::Ranged:
    return traits.rangedDamagePercent;
  case MoveRange::Area:
    return traits.areaDamagePercent;
  case MoveRange::None:
  case MoveRange::Self:
    break;
  }
  return 0;
}

} // namespace

bool traitsChange(const BattleMove& move) {
  return !move.finisher && !move.counter;
}

std::int32_t traitDamageRise(const BattleContext& context, const AttackInFlight& attack) {
  const BattleMove& move = context.moves->at(attack.move);
  if (!traitsChange(move)) {
    return 0;
  }
  const Fighter& attacker = context.fighter(attack.attacker);
  const ruleset::TraitEffects& traits = attacker.combatant.traits;
  std::int32_t rise = rangeRise(traits, move.range);
  const std::int32_t maxHp = std::max(attacker.stats.maxHp, 1);
  for (const ruleset::LowHpRise& low : traits.lowHp) {
    if (attacker.hp * Hundred < low.belowPercent * maxHp) {
      rise += low.damagePercent;
    }
  }
  if (context.state->versus()) {
    rise += traits.versusDamagePercent;
  }
  if (attack.firstHit) {
    rise += traits.firstHitDamagePercent;
  }
  return rise;
}

std::int32_t weatherDamageRise(const BattleContext& context, const AttackInFlight& attack) {
  const BattleMove& move = context.moves->at(attack.move);
  return traitsChange(move) ? context.state->weather.percentOf(move.special) : 0;
}

std::int32_t traitDamageTaken(const BattleContext& context, const AttackInFlight& attack,
                              std::int32_t damage) {
  const std::int32_t percent = context.fighter(attack.defender).combatant.traits.damageTakenPercent;
  if (percent == 0 || !traitsChange(context.moves->at(attack.move))) {
    return damage;
  }
  return std::max(ruleset::withPercent(damage, percent), 0);
}

} // namespace dwe::game::battle
