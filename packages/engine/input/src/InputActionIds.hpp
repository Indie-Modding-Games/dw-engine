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
inline constexpr std::string_view Care = "care";
// The poop kit's one-key pickup on the field (apps/docs/reference/poop-care.md).
inline constexpr std::string_view Scoop = "scoop";
inline constexpr std::string_view Sprint = "sprint";
inline constexpr std::string_view DebugConsole = "debug_console";
inline constexpr std::string_view DevMenu = "dev_menu";
inline constexpr std::string_view DevMenuCtrl = "dev_menu_ctrl";
inline constexpr std::string_view DevMenuShift = "dev_menu_shift";
inline constexpr std::string_view ReportBug = "report_bug";
inline constexpr std::string_view Screenshot = "screenshot";
inline constexpr std::string_view DebugMapOverlay = "debug_map_overlay";
inline constexpr std::string_view DebugTimeDay = "debug_time_day";
inline constexpr std::string_view DebugTimeDusk = "debug_time_dusk";
inline constexpr std::string_view DebugTimeNight = "debug_time_night";
inline constexpr std::string_view DebugNextMap = "debug_next_map";
// The menus' directions: the arrows and the left stick everywhere. The movement keys and the cross
// (the pad's D-pad) give them too, but where a screen gives those controls a use of its own, as the
// battle's stances (apps/docs/architecture/controls.md).
inline constexpr std::string_view NavUp = "nav_up";
inline constexpr std::string_view NavDown = "nav_down";
inline constexpr std::string_view NavLeft = "nav_left";
inline constexpr std::string_view NavRight = "nav_right";
inline constexpr std::string_view CrossUp = "cross_up";
inline constexpr std::string_view CrossDown = "cross_down";
inline constexpr std::string_view CrossLeft = "cross_left";
inline constexpr std::string_view CrossRight = "cross_right";
// A Folder battle's quick commands: the stances on the letters and the pad's D-pad, the
// techniques' slots on the number keys, and the next foe on E and the pad's right shoulder.
inline constexpr std::string_view BattleStanceAggressive = "battle_stance_aggressive";
inline constexpr std::string_view BattleStanceHold = "battle_stance_hold";
inline constexpr std::string_view BattleStanceDistance = "battle_stance_distance";
inline constexpr std::string_view BattleStanceDefend = "battle_stance_defend";
inline constexpr std::string_view BattleSlot1 = "battle_slot_1";
inline constexpr std::string_view BattleSlot2 = "battle_slot_2";
inline constexpr std::string_view BattleSlot3 = "battle_slot_3";
inline constexpr std::string_view BattleSlot4 = "battle_slot_4";
inline constexpr std::string_view BattleTarget = "battle_target";
// The card duel's table: a card of the hand as points, a new hand, a closer look at a card and the
// duel's menu, which goes back from anything open.
inline constexpr std::string_view CardCharge = "card_charge";
inline constexpr std::string_view CardRedraw = "card_redraw";
inline constexpr std::string_view CardLook = "card_look";
inline constexpr std::string_view CardMenu = "card_menu";
// The deck builder: the cursor's card out of the deck, from the cards to the deck, the filters, the
// free places filled, another name, the deck's menu, and the pages of the cards.
inline constexpr std::string_view DeckRemove = "deck_remove";
inline constexpr std::string_view DeckSide = "deck_side";
inline constexpr std::string_view DeckFilters = "deck_filters";
inline constexpr std::string_view DeckComplete = "deck_complete";
inline constexpr std::string_view DeckRename = "deck_rename";
inline constexpr std::string_view DeckMenu = "deck_menu";
inline constexpr std::string_view DeckPagePrevious = "deck_page_previous";
inline constexpr std::string_view DeckPageNext = "deck_page_next";
// The world map's tools, and its panning with the right stick.
inline constexpr std::string_view MapZoomIn = "map_zoom_in";
inline constexpr std::string_view MapZoomOut = "map_zoom_out";
inline constexpr std::string_view MapHome = "map_home";
inline constexpr std::string_view MapGoal = "map_goal";
inline constexpr std::string_view MapFilters = "map_filters";
inline constexpr std::string_view MapSearch = "map_search";
inline constexpr std::string_view MapLegend = "map_legend";
inline constexpr std::string_view MapFriend = "map_friend";
inline constexpr std::string_view MapBack = "map_back";
inline constexpr std::string_view MapPanLeft = "map_pan_left";
inline constexpr std::string_view MapPanRight = "map_pan_right";
inline constexpr std::string_view MapPanUp = "map_pan_up";
inline constexpr std::string_view MapPanDown = "map_pan_down";

} // namespace dwe::input::actions
