#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::battle {

// The optional `battle_extras` section (packages/content/schemas/ruleset_battle_extras.schema.json,
// apps/docs/reference/battle.md «Ruleset extras»): rules the original does not have, each one off
// unless the section turns it on. A ruleset without the section plays the original's battle.
inline constexpr std::string_view ExtrasSectionName = "battle_extras";

// A technique hit that is critical deals damagePercent of its damage; a finisher only with
// `finishers`, a blocked hit's chip never. Each listed spark kind (a base specialty's colour)
// bursts on the hit.
struct CriticalRules {
  bool on = false;
  std::int32_t chancePercent = 0;
  std::int32_t damagePercent = 100;
  bool finishers = false;
  std::vector<std::int32_t> burst;
};

// A won battle gives each stat at least strongest enemy's stat × the enemy count's factor /
// divisor, and at least `atLeast`.
struct WinStatGainRules {
  bool on = false;
  std::int32_t divisor = 0;
  std::int32_t atLeast = 0;
};

// A won battle's bits: percent of what the beaten enemies leave.
struct WonBitsRules {
  std::int32_t percent = 100;
};

// Stats past the original's 999: the battle's stat cap, an ordinary technique's offense tail past
// the difference cap (power × excess / ((excess + half) × divisor) more) and the defense curve
// (above `knee` and the attacker's offense, the power at the knee × scale / (scale + excess)).
struct StatScalingRules {
  std::int32_t statCap = 0;
  std::int32_t offenseTailHalf = 0;
  std::int32_t offenseTailDivisor = 0;
  std::int32_t defenseKnee = 0;
  std::int32_t defenseScale = 0;
};

// An enemy's choice of technique: one under weakPowerBelow that it used last weighs repeatPercent
// of its weight, and an empty slot (waiting) weighs emptySlotPercent of its own, at least
// emptySlotMin when it had any.
struct EnemyVarietyRules {
  bool on = false;
  std::int32_t weakPowerBelow = 0;
  std::int32_t repeatPercent = 100;
  std::int32_t emptySlotPercent = 100;
  std::int32_t emptySlotMin = 0;
};

// What a wild enemy evolves into: the species, and its moves (none: the species' own list).
struct WildEvolutionTarget {
  std::string species;
  std::vector<std::string> moves;
};

// A weaker wild enemy may evolve once in a fight (apps/docs/modules/game/battle.md «Wild
// evolution»): the first time its HP falls to rollHpPercent, a roll; or, in a low-HP battle, at
// lowHpThreshold. The change freezes the fight for freezeFrames and swaps the species at
// changeFrame. Only with the player's wild_evolution option too.
struct WildEvolutionRules {
  bool on = false;
  std::map<std::string, WildEvolutionTarget, std::less<>> targets;
  std::int32_t rollHpPercent = 50;
  std::int32_t chance = 10;
  std::int32_t chanceFar = 15;
  std::int32_t farStages = 2;
  std::int32_t strengthPercent = 150;
  std::int32_t partnerHpPercent = 30;
  // The new form's stats in percent of the enemy's, by the new form's level.
  std::map<std::int32_t, std::int32_t> statPercent;
  std::int32_t hpPercent = 60;
  std::int32_t bitsPercent = 200;
  std::int32_t lowHpChance = 10;
  std::int32_t lowHpThreshold = 33;
  std::int32_t waitFrames = 100;
  std::int32_t freezeFrames = 35;
  std::int32_t changeFrame = 21;
};

struct BattleExtraRules {
  CriticalRules critical;
  WinStatGainRules winStatGain;
  WonBitsRules wonBits;
  StatScalingRules statScaling;
  EnemyVarietyRules enemyVariety;
  WildEvolutionRules wildEvolution;
};

// Reads the section; every block is optional.
core::Result<BattleExtraRules> readBattleExtraRules(const ruleset::Section& section);

core::Result<void> checkBattleExtrasSection(const ruleset::Section& section);

// The least a won battle gives a stat: none while the rule is off.
[[nodiscard]] std::int32_t winMinimum(const WinStatGainRules& rule, std::int32_t strongest,
                                      std::int32_t factor);

} // namespace dwe::game::battle
