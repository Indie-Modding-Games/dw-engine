#pragma once

namespace dwe::app {
struct PlayParts;
} // namespace dwe::app

namespace dwe::app::playing {

// The player's settings a new game starts with (chibi style, smooth motion, the HUD's and the
// battles' options, the play options).
void applyStartSettings(PlayParts& parts);
// The weather, the seasons, the minimap, the save indicator, the autosave, the HUD and the tuning
// panel, last as the game starts.
void startWorld(PlayParts& parts);

} // namespace dwe::app::playing
