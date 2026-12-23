#pragma once

#include <WorldChartBrowser.hpp>
#include <WorldChartFilters.hpp>

#include <glm/vec4.hpp>

namespace dwe::app {

// The skin's colours for what the game draws of the world map, which the document reports
// (world_map.look).
struct WorldMapLook {
  glm::vec4 accent{1.0F, 0.894F, 0.361F, 1.0F};
  glm::vec4 ring{0.09F, 0.114F, 0.2F, 1.0F};
  glm::vec4 road{1.0F, 0.945F, 0.749F, 1.0F};
  glm::vec4 roadEdge{0.227F, 0.165F, 0.11F, 1.0F};
  // The sea's colour, and how much of it in place of its own.
  glm::vec4 sea{0.106F, 0.275F, 0.69F, 0.34F};
  float saturation = 1.0F;
  float contrast = 1.0F;

  friend bool operator==(const WorldMapLook&, const WorldMapLook&) = default;
};

// Everything a frame of the world map is drawn from.
struct WorldMapPicture {
  const game::world_chart::Visit& visit;
  const game::world_chart::View& view;
  const game::world_chart::Selection& selection;
  const game::world_chart::Plan& plan;
  const game::world_chart::Filters& filters;
  const WorldMapLook& look;
  // Since the map opened, and since the last frame.
  float seconds = 0.0F;
  float frameSeconds = 0.0F;
};

} // namespace dwe::app
