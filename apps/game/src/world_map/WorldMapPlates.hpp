#pragma once

#include <WorldChart.hpp>

#include <glm/vec2.hpp>

#include <optional>

namespace dwe::app {

struct WorldMapScene;

// The plates on show, in pixels from the chart's corner: the pointed point's, and the corner of
// the player's own, which gives way to it.
struct WorldMapPlates {
  std::optional<game::world_chart::Box> told;
  std::optional<glm::vec2> own;
};

// The open card already tells of the chosen point, so that one has no plate.
[[nodiscard]] WorldMapPlates worldMapPlates(const WorldMapScene& scene);

} // namespace dwe::app
