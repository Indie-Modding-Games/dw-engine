#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace dwe::game::battle {

struct MpDiscount {
  std::int32_t brain = 0;
  std::int32_t percent = 0;
};

struct ConditionRules {
  std::int32_t statPenaltyPercent = 0;
  std::int32_t mpCostExtraPercent = 0;
  // Highest brain first.
  std::vector<MpDiscount> mpDiscounts;
};

struct EndingRules {
  std::int32_t fleeFrames = 0;
  std::int32_t fleeIgnoresHitsFrom = 0;
  std::int32_t reviveFrames = 0;
  std::int32_t reviveCountdownShownAt = 0;
  // battle_tick.c: handleCommands: on this flee frame, with the partner standing, the screen starts
  // to fade to black over fleeFadeFrames (fadeToBlack(0x14)); handleFleeing: the player runs out
  // toward a point this far past the spawn point it entered the map on.
  std::int32_t fleeFadeFrom = 0;
  std::int32_t fleeFadeFrames = 0;
  std::int32_t fleeWayOut = 0;
  // An engine fix: a battle without flee where nobody can pay for a move ends after this long.
  std::int32_t stalemateSeconds = 0;
};

// What a battle's outcome does to the partner's care values.
struct CareChange {
  std::int32_t happiness = 0;
  std::int32_t discipline = 0;
  std::int32_t tiredness = 0;
  std::int32_t battles = 0;
};

struct ConsequenceRules {
  CareChange victory;
  CareChange flee;
  CareChange defeat;
  std::int32_t afterBattleTiredness = 0;
  std::int32_t afterBattleFood = 0;
  std::int32_t mpTirednessBelowPercent = 0;
  std::int32_t mpTirednessScale = 0;
  std::int32_t defeatLives = 0;
  std::int32_t elapsedMinutes = 0;
};

struct StatGainFallback {
  std::int32_t hpLostPercent = 0;
  std::int32_t attacks = 0;
  std::int32_t bigHits = 0;
  std::int32_t blocks = 0;
  std::int32_t speedHpLostPercent = 0;
  std::int32_t brainAttacks = 0;
  std::int32_t brainBigHits = 0;
};

struct RewardRules {
  std::vector<std::int32_t> enemyFactors;
  std::int32_t partnerScale = 0;
  StatGainFallback fallback;
  std::vector<std::string> noDropMaps;
  std::int32_t trackedMoves = 0;
};

// What a battle's end does: the partner's condition, how it ends, its care consequences and
// rewards.
struct BattleAftermathRules {
  ConditionRules condition;
  EndingRules ending;
  ConsequenceRules consequences;
  RewardRules rewards;
};

} // namespace dwe::game::battle
