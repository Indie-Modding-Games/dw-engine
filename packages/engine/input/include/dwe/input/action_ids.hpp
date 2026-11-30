#pragma once

#include <string_view>

namespace dwe::input::actions {

inline constexpr std::string_view Confirm = "confirm";
inline constexpr std::string_view Cancel = "cancel";
inline constexpr std::string_view Menu = "menu";
inline constexpr std::string_view Pause = "pause";
inline constexpr std::string_view Settings = "settings";
inline constexpr std::string_view WorldMap = "world_map";
inline constexpr std::string_view MoveLeft = "move_left";
inline constexpr std::string_view MoveRight = "move_right";
inline constexpr std::string_view MoveUp = "move_up";
inline constexpr std::string_view MoveDown = "move_down";
inline constexpr std::string_view Walk = "walk";
inline constexpr std::string_view Alt = "alt";
inline constexpr std::string_view Extra = "extra";
inline constexpr std::string_view TabPrevious = "tab_previous";
inline constexpr std::string_view TabNext = "tab_next";
inline constexpr std::string_view BattleSpeed = "battle_speed";
inline constexpr std::string_view Help = "help";
inline constexpr std::string_view Trade = "trade";
inline constexpr std::string_view DebugConsole = "debug_console";
inline constexpr std::string_view DevMenu = "dev_menu";
inline constexpr std::string_view DevMenuCtrl = "dev_menu_ctrl";
inline constexpr std::string_view DevMenuShift = "dev_menu_shift";
inline constexpr std::string_view ReportBug = "report_bug";
inline constexpr std::string_view DebugMapOverlay = "debug_map_overlay";
inline constexpr std::string_view DebugTimeDay = "debug_time_day";
inline constexpr std::string_view DebugTimeDusk = "debug_time_dusk";
inline constexpr std::string_view DebugTimeNight = "debug_time_night";
inline constexpr std::string_view DebugNextMap = "debug_next_map";

} // namespace dwe::input::actions
