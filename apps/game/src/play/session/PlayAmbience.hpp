#pragma once

namespace dwe::app {

struct PlayParts;

namespace playing {

// Gives the nature sound this frame's map, listener, hour, weather and scene.
void updateAmbience(PlayParts& parts, double seconds);

} // namespace playing

} // namespace dwe::app
