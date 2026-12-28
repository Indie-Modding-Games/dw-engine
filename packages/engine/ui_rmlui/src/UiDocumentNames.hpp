#pragma once

#include <string_view>

namespace dwe::ui {

// The HUD contract: the ids of the elements the UI fills in every document that has them
// (docs/architecture/ui.md).
namespace hud {
// The round minimap's disc: the element a skin draws with `decorator: minimap-disc`, which fills
// its box with the map round the player, north-up (minimap.hpp: minimapDiscView). The markers are
// positioned in percent of it: the player always in the middle, the partner where it stands, or on
// the rim when it is out of view (the class "pinned").
inline constexpr std::string_view MinimapFrame = "minimap-frame";
// The current map's name, as text in the player's language.
inline constexpr std::string_view MinimapName = "minimap-name";
// The markers, placed with left, top and a rotate() transform, and hidden with display: none.
inline constexpr std::string_view MinimapPlayer = "minimap-player";
inline constexpr std::string_view MinimapPartner = "minimap-partner";
// The enemies on the map (an engine improvement; the original has no minimap): the UI fills this
// element of #minimap-frame with one <img class="marker enemy"> per enemy in view, with the ids
// MinimapEnemyPrefix 1, 2..., placed in percent of the frame as the partner, and hides the ones it
// does not need (display: none). An enemy out of the disc's view (MinimapMarkRim) is hidden, not
// pinned. The element goes before the partner's and the player's markers so they draw over the
// enemies.
inline constexpr std::string_view MinimapEnemies = "minimap-enemies";
inline constexpr std::string_view MinimapEnemyPrefix = "minimap-enemy-";
// The items lying on the ground (an engine improvement): the same as the enemies, one <img
// class="marker item"> per item in view, with the ids MinimapItemPrefix 1, 2... The element goes
// before the enemies' so an enemy draws over an item at the same place.
inline constexpr std::string_view MinimapItems = "minimap-items";
inline constexpr std::string_view MinimapItemPrefix = "minimap-item-";
// The ways out of the map, and who there is to talk to and to buy from: filled as the enemies are,
// with <img class="marker door">, "marker talker" and "marker shop". A door the game names waits on
// the rim (class pinned) when it is out of view.
inline constexpr std::string_view MinimapDoors = "minimap-doors";
inline constexpr std::string_view MinimapDoorPrefix = "minimap-door-";
inline constexpr std::string_view MinimapTalkers = "minimap-talkers";
inline constexpr std::string_view MinimapTalkerPrefix = "minimap-talker-";
inline constexpr std::string_view MinimapShops = "minimap-shops";
inline constexpr std::string_view MinimapShopPrefix = "minimap-shop-";
} // namespace hud

// <body data-ui-fit="window">: the screen is laid out for the whole window, so the menus' half
// steps (DpScale.hpp) do not apply while it shows.
inline constexpr const char* FitAttribute = "data-ui-fit";
inline constexpr std::string_view WindowFit = "window";

// The attribute that gives an element its text by key, in the player's language: <span
// text-key="hud.menu"/>. The UI fills the element when the document loads and again when the
// language changes (Ui::refreshTexts).
inline constexpr std::string_view TextKeyAttribute = "text-key";
// The class every document's <body> has while the player's language is the one of the original's
// word pictures (its menu labels: ITEM, MENU, COUNT...), set with the text keys: a skin shows a
// picture under it and the text key's words without it (docs/architecture/localization.md).
inline constexpr std::string_view MenuArtClass = "use-menu-art";
inline constexpr std::string_view MenuArtLanguage = "en";
// A document whose <body> has this attribute plays its own sounds (its game sends them, as the
// original's egg box does): the keys pressed in it cue no menu sound.
inline constexpr std::string_view OwnSoundsAttribute = "own-sounds";

} // namespace dwe::ui
