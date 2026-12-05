#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "folder/BattleFolderRules.hpp"

namespace dwe::game::battle {

struct JoiningRules {
  // chances[partner type - 1][enemy type - 1].
  std::array<std::array<std::int32_t, 3>, 3> chances{};
  std::int32_t untypedChance = 0;
  std::string bellItem;
  std::int32_t bellRoll = 0;
  std::string repelItem;
  std::int32_t repelRoll = 0;
  // The maps where an NPC behind a wall from the player or the partner does not join (btl.c:
  // isScreenConcave, CONCAVE_SCREENS).
  std::vector<std::string> concaveMaps;
};

// A versus match between two players' registered partners (vs_main.c, vs_combat.c).
struct VersusRules {
  // The series a match may be: the number of battles (VS__BATTLE_COUNTS); a series of n needs n
  // registered partners on each side.
  std::vector<std::int32_t> series;
  // Each battle's clock (VS__combatInit: VS_addFighterCounter(99)).
  std::int32_t timeLimitSeconds = 0;
  // The arenas the players choose from (vs_select.c: VS__tickSelectMap), by their number in the
  // tournament's arenas (tournament.yaml: arena.arenas).
  std::vector<std::int32_t> arenas;
};

// A co-op battle's enemies by how many partners fight (apps/docs/architecture/coop-difficulty.md
// §5): percents of the original value, one per count of partners from 1 to CoopScalingPartners.
inline constexpr std::size_t CoopScalingPartners = 4;
struct CoopScalingTable {
  std::array<std::int32_t, CoopScalingPartners> hpPercent{};
  std::array<std::int32_t, CoopScalingPartners> mpPercent{};
  std::array<std::int32_t, CoopScalingPartners> offensePercent{};
  std::array<std::int32_t, CoopScalingPartners> finisherFillPercent{};
};

// An engine addition: the original has no co-op. The tables of normal and fixed fights (trigger
// 1), what each helper (a player there whose partner does not fight) adds to the enemies' HP, and
// what the hard level adds to it on top.
struct CoopScalingRules {
  CoopScalingTable normal;
  CoopScalingTable fixed;
  std::int32_t helperHpPercent = 0;
  std::int32_t hardHpBonusPercent = 0;
};

// An engine improvement (the original has none): the enemies of the hard difficulty
// (difficulty.yaml). Percents of each enemy's own stats, the least of its hits on the partner in
// percent of the same hit against defense 0, and the late step: an enemy with more maximum HP
// than lateFromHp gets up to lateHpPercent of it, in a straight line to lateFullHp, and a floor
// up to lateFloorPercent over the stepped HP. The defaults change nothing.
struct EnemyDifficultyRules {
  std::int32_t hpPercent = 100;
  std::int32_t offensePercent = 100;
  std::int32_t defensePercent = 100;
  std::int32_t speedPercent = 100;
  std::int32_t brainPercent = 100;
  std::int32_t finisherPowerPercent = 100;
  std::int32_t damageFloorPercent = 0;
  std::int32_t hpCap = 0;
  std::int32_t statCap = 0;
  bool fixedFights = false;
  std::int32_t lateFromHp = 0;
  std::int32_t lateFullHp = 0;
  std::int32_t lateHpPercent = 100;
  std::int32_t lateFloorPercent = 0;
};

// Who joins a battle and the rules of the other battle modes.
struct BattleModeRules {
  JoiningRules joining;
  // None in a ruleset without versus matches.
  std::optional<VersusRules> versus;
  // None in a ruleset without co-op scaling: co-op battles keep the original numbers.
  std::optional<CoopScalingRules> coopScaling;
  // None in a ruleset without the Folder battle.
  std::optional<FolderRules> folder;
  EnemyDifficultyRules enemyDifficulty;
};

} // namespace dwe::game::battle
