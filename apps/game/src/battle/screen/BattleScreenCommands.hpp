#pragma once

#include <string_view>

namespace dwe::app {

// The battle screen's document and the commands it sends.
inline constexpr std::string_view BattleDocument = "battle";
inline constexpr std::string_view BattleCommandName = "battle_command";
inline constexpr std::string_view BattleChargeCommand = "battle_charge";
inline constexpr std::string_view BattleCloseCommand = "battle_close";
// The end box's count: a point or a bit counted, and the bits all in (the sounds of battle_ui.c).
inline constexpr std::string_view BattleEndCountCommand = "battle_end_count";
inline constexpr std::string_view BattleEndCountedCommand = "battle_end_counted";
// The tamer's bag (battle_tick.c: tamerTickBattle opens it with its own button): open, close, and
// throw the item of a slot (the command's number) to the partner. The bag is the field's own
// (inventory.c: addInventoryUI, the partner menu's items page); its Use throws the item.
inline constexpr std::string_view BattleBagOpenCommand = "battle_bag_open";
inline constexpr std::string_view BattleBagCloseCommand = "battle_bag_close";
inline constexpr std::string_view BattleThrowCommand = "battle_throw";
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
