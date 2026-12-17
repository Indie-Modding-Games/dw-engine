#include "rules/BattleEnemyDifficulty.hpp"

#include <algorithm>
#include <cstdint>

#include "core/BattleNumbers.hpp"

namespace dwe::game::battle {

namespace {

bool applies(const EnemyDifficultyRules& rules, bool fixed) {
  return !fixed || rules.fixedFights;
}

std::int64_t lateShare(std::int64_t value, std::int64_t from, std::int64_t full,
                       std::int64_t span) {
  if (value <= from) {
    return 0;
  }
  if (full <= from) {
    return span;
  }
  return span * (std::min(value, full) - from) / (full - from);
}

std::int64_t steppedHp(const EnemyDifficultyRules& rules, std::int64_t hp) {
  return hp + (hp * lateShare(hp, rules.lateFromHp, rules.lateFullHp, rules.lateHpPercent - 100) /
               WideHundred);
}

std::int32_t difficultyScaled(std::int64_t value, std::int32_t percent, std::int32_t cap,
                              std::int32_t own) {
  const std::int64_t next = value * percent / WideHundred;
  return static_cast<std::int32_t>(std::min<std::int64_t>(next, std::max(cap, own)));
}

} // namespace

CombatStats difficultyStats(const EnemyDifficultyRules& rules, const CombatStats& stats,
                            bool fixed) {
  if (!applies(rules, fixed)) {
    return stats;
  }
  return {.maxHp = std::max(1, difficultyScaled(steppedHp(rules, stats.maxHp), rules.hpPercent,
                                                rules.hpCap, stats.maxHp)),
          .maxMp = stats.maxMp,
          .offense =
              difficultyScaled(stats.offense, rules.offensePercent, rules.statCap, stats.offense),
          .defense =
              difficultyScaled(stats.defense, rules.defensePercent, rules.statCap, stats.defense),
          .speed = difficultyScaled(stats.speed, rules.speedPercent, rules.statCap, stats.speed),
          .brain = difficultyScaled(stats.brain, rules.brainPercent, rules.statCap, stats.brain)};
}

std::int32_t damageFloorPercent(const EnemyDifficultyRules& rules, const CombatStats& stats,
                                bool fixed) {
  if (!applies(rules, fixed)) {
    return 0;
  }
  const std::int64_t fullHp =
      rules.lateFullHp * static_cast<std::int64_t>(rules.lateHpPercent) / WideHundred;
  const auto late = static_cast<std::int32_t>(
      lateShare(steppedHp(rules, stats.maxHp), rules.lateFromHp, fullHp, rules.lateFloorPercent));
  return std::max(rules.damageFloorPercent, late);
}

std::int32_t withDamageFloor(std::int32_t damage, std::int32_t zeroDefense, std::int32_t percent) {
  if (percent <= 0 || zeroDefense <= 0) {
    return damage;
  }
  const std::int64_t floor =
      ((static_cast<std::int64_t>(zeroDefense) * percent) + WideHundred - 1) / WideHundred;
  return static_cast<std::int32_t>(std::max<std::int64_t>(damage, floor));
}

std::int32_t enemyFinisherPower(const EnemyDifficultyRules& rules, std::int32_t power, bool fixed) {
  if (!applies(rules, fixed)) {
    return power;
  }
  return static_cast<std::int32_t>(static_cast<std::int64_t>(power) * rules.finisherPowerPercent /
                                   WideHundred);
}

} // namespace dwe::game::battle
