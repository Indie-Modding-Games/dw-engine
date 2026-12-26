#pragma once

#include <Figures.hpp>
#include <MapDocument.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace dwe::game::field {

using assets::cellsUnder;

// A point of the original's x and z in world space, at the height the figure stands on.
[[nodiscard]] glm::vec3 worldAt(const FigureOnMap& figure, glm::ivec2 point);

} // namespace dwe::game::field
