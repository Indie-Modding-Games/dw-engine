#pragma once

#include <FieldClock.hpp>

#include <string_view>

#include "shared_pause.hpp"

namespace dwe::app {

struct PlayParts;

} // namespace dwe::app

namespace dwe::app::playing {

// What the play's screens hold now, read off the game's parts by its facets, tick, presenter and
// controller alike.

// What the keyboard typed, for the story's naming box while it is open (takesText).
[[nodiscard]] bool takesText(const PlayParts& parts);
// Whether a click on the ground is a walk order now: the last tick gave the field the player's
// walk and nothing held him (no script or textbox, care scene, map change or screen).
[[nodiscard]] bool walksByPointer(const PlayParts& parts);
// Whether a click chooses where the figure the player rides goes (game::field::FigureRide).
[[nodiscard]] bool ridesByPointer(const PlayParts& parts);
// Whether a story script or section runs or is about to start.
[[nodiscard]] bool storyBusy(const PlayParts& parts);
[[nodiscard]] LocalScreens localScreens(const PlayParts& parts);
// A menu, partner page or dialog of this player's is open (localScreensBusy).
[[nodiscard]] bool localScreensBusy(const PlayParts& parts);
// A menu, partner page or question of this player's covers the field (localMenusOpen).
[[nodiscard]] bool localMenusOpen(const PlayParts& parts);
void putAwayFieldMenus(PlayParts& parts);
[[nodiscard]] bool paused(const PlayParts& parts);
// How the field animates: running, resting behind the game menu, in a battle or frozen
// (FieldClock.hpp).
[[nodiscard]] features::field::FieldClock fieldClock(const PlayParts& parts);
// A screen, a scene or a battle that stops the field, the menus aside.
[[nodiscard]] bool screenStops(const PlayParts& parts);
// The screens besides a battle that stop the field.
[[nodiscard]] bool otherScreenStops(const PlayParts& parts);
// The screens that hold the player while the world's clock runs on.
[[nodiscard]] bool heldScreenOpen(const PlayParts& parts);
// How much the map change's or the sleep's fade takes away from the screen, from 0 to 1.
[[nodiscard]] float fadeLevel(const PlayParts& parts);
// A species' size in the field (its patch's field_scale, else 1), which the portrait keeps too.
[[nodiscard]] float speciesScale(const PlayParts& parts, std::string_view species);
[[nodiscard]] bool safeForMenuEntry(const PlayParts& parts);
// What keeps the game from being saved as it is now (a battle, a script, a scene), or empty when
// the field is free.
[[nodiscard]] std::string_view busyWith(const PlayParts& parts);
// Whether a fade runs (fade.c: FADE_PROTECTION, or any other fade darkening the screen): the
// pause and the pad's Select options wait for its end (utils2.c: handlePause).
[[nodiscard]] bool fadeProtected(const PlayParts& parts);
// Why the game menu stays shut now (player_menu_gate.hpp: a fade, a script, the dialogue, a
// battle or scene, the player held), or empty when Tab or the HUD's button opens it.
[[nodiscard]] std::string_view menuShutBy(const PlayParts& parts);

} // namespace dwe::app::playing
