#pragma once

#include <CoreMath.hpp>
#include <MapDocument.hpp>

namespace dwe::game::field {

// Where a player saved at `at` stands when the save loads: there, or, inside a wall or off the
// grid, on the nearest cell with room and no trigger. The curling's end could walk the player out
// of Penguinmon's shore, and the recruit's autosave kept that place.
glm::vec3 savedPlayerSpot(const assets::MapCollision& collision, glm::vec3 at, float radius);

} // namespace dwe::game::field
