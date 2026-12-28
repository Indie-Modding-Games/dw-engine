#pragma once

#include <DigimonTable.hpp>
#include <GameSession.hpp>
#include <UiMinimap.hpp>

#include <vector>

#include "minimap_setting.hpp"

namespace dwe::app {

struct PlayParts;

} // namespace dwe::app

namespace dwe::app::playing {

// What the play publishes over the field each frame: the minimap's marks, the danger alert, the
// recruit bar, the butterfly, the evolution notice and the bug report's snapshot.

// The evolution notices for this frame: the cancel prompt and the short-life warning.
void publishEvolutionNotice(PlayParts& parts, double frameSeconds);
[[nodiscard]] bool partnerLifeShort(const PlayParts& parts);
// The enemies the minimap marks now: none while minimap_enemies is off.
[[nodiscard]] std::vector<ui::MinimapMarker> minimapEnemyMarkers(PlayParts& parts);
// The danger alert's marks (danger_alert.hpp), published when they changed.
void publishDangerMarks(PlayParts& parts, bool fieldRunning, const assets::DigimonTable* species);
// The farm bubble (care/field/FarmBubble.hpp), published when it changed.
void publishFarmBubble(PlayParts& parts, bool fieldRunning);
// Publishes hud.minimap_allowed when it changes.
// Draws the minimap of the map's collision and of the step cells that change the map now again
// (on entering a map, after a preview swapped it in place or a trigger changed those cells).
void refreshMinimap(PlayParts& parts);
// The items lying on the ground the minimap marks now: none while minimap_items is off.
[[nodiscard]] std::vector<ui::MinimapMarker> minimapItemMarkers(const PlayParts& parts);
// The minimap's ways out and people (MinimapMarks.hpp), and the place the nearest way out leads
// to, handed over when they changed.
void publishMinimapMarks(PlayParts& parts, double frameSeconds);
void publishMinimapAllowed(PlayParts& parts, const MinimapScene& scene);
// The shop job's progress bar (ShopJobBar.hpp), published when what it shows changed.
void publishShopJob(PlayParts& parts);
// The sulking partner's butterfly (butterfly.c), shown or taken away.
void showButterfly(PlayParts& parts, bool partnerNormal, const session::GameSession& session);
// Keeps a snapshot of the game while the field is free, every few seconds, for a bug report
// made while it is not.
void keepFieldSnapshot(PlayParts& parts, double frameSeconds);

} // namespace dwe::app::playing
