#pragma once

#include "world_map/WorldMapInk.hpp"
#include "world_map/WorldMapPicture.hpp"

namespace dwe::app {

// The roads the player knows of, the ones over the sea between lands and the way to the goal, over
// the ground.
void drawWorldMapRoads(const WorldMapPicture& picture, WorldMapInk& ink);

} // namespace dwe::app
