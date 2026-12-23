#pragma once

#include <WorldChart.hpp>

#include <vector>

namespace dwe::game::world_chart {

// The triangles that fill an outline, three points each, whichever way it turns. An outline that
// crosses itself fills as far as it can.
[[nodiscard]] std::vector<glm::vec2> trianglesOf(const Outline& outline);

} // namespace dwe::game::world_chart
