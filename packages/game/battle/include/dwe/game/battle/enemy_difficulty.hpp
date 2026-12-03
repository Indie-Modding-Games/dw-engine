#pragma once

#include <dwe/game/battle/combatant.hpp>
#include <dwe/game/battle/rules.hpp>

#include <cstdint>

namespace dwe::game::battle {

// An enemy of the hard difficulty (EnemyDifficultyRules, apps/docs/modules/game/battle.md, "Hard
// difficulty"): its stats from its own, the late step first. A fixed fight (trigger 1) keeps its
// own unless the rules take fixed fights. MP never changes.
[[nodiscard]] CombatStats difficultyStats(const EnemyDifficultyRules& rules,
                                          const CombatStats& stats, bool fixed);

// The least share of the same hit against defense 0 that this enemy's hits on a partner do, the
// larger of the hard floor and the late one; 0 for none.
[[nodiscard]] std::int32_t damageFloorPercent(const EnemyDifficultyRules& rules,
                                              const CombatStats& stats, bool fixed);

// `damage` raised to `percent` of `zeroDefense`, rounded up.
[[nodiscard]] std::int32_t withDamageFloor(std::int32_t damage, std::int32_t zeroDefense,
                                           std::int32_t percent);

// The power of an enemy finisher.
[[nodiscard]] std::int32_t enemyFinisherPower(const EnemyDifficultyRules& rules, std::int32_t power,
                                              bool fixed);

} // namespace dwe::game::battle
