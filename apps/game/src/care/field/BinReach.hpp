#pragma once

#include <CarerBins.hpp>
#include <FieldRules.hpp>

#include <glm/vec3.hpp>

namespace dwe::app {

// How far a point on the ground is from the bin's solid cell, whatever its place in the cell.
[[nodiscard]] float distanceToBin(const game::carer::TrashBin& bin, glm::vec3 at);

// The farthest from a solid cell the player stops against it: the body's probe (FieldGrid.hpp:
// stepCollides) and the longest step, which is not taken when it would enter the cell.
[[nodiscard]] float contactReach(const game::field::FieldRules& rules);

} // namespace dwe::app
