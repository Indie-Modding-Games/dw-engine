#pragma once

#include <string_view>

namespace dwe::app {

// The battle screen's document and its settings (its commands are BattleScreenController's).
inline constexpr std::string_view BattleDocument = "battle";
// What the battle screen shows: the fight or the end box.
inline constexpr std::string_view BattlePhaseSetting = "battle.phase";
// Whether a battle runs, from its opening to the end box's close: the HUD hides what the battle's
// panels would overlap (the minimap, which the original lacks).
inline constexpr std::string_view BattleActiveSetting = "battle.active";
inline constexpr std::string_view IntroPhase = "intro";
inline constexpr std::string_view FightPhase = "fight";
// A victory's poses before the end box (battle_main.c: BTL_handleVictorySequence): no box, no
// input.
inline constexpr std::string_view VictoryPhase = "victory";
inline constexpr std::string_view EndPhase = "end";
// After the end box, while the command strip goes back up (battle_main.c:777).
inline constexpr std::string_view ClosingPhase = "closing";

} // namespace dwe::app
