#pragma once

#include <WorldChart.hpp>

#include <glm/vec2.hpp>

#include <optional>
#include <vector>

namespace dwe::app {

struct WorldMapScene;

// The sizes of the player's plate and of the pointed point's, the panels and the other players'
// marks, as the document last laid them out, in pixels.
struct WorldMapPlateRoom {
  glm::vec2 size{0.0F};
  glm::vec2 toldSize{0.0F};
  std::vector<game::world_chart::Box> panels;
};

// A plate and what it tells of: a spot of the chart and what stands on it, over and to each side,
// in pixels of a 1920 x 1080 screen.
struct WorldMapPlate {
  glm::vec2 at{0.0F};
  glm::vec2 size{0.0F};
  float over = 0.0F;
  float aside = 0.0F;
};

[[nodiscard]] WorldMapPlate worldMapOwnPlate(const WorldMapScene& scene);

// Where a plate goes: over its spot or beside it, where it covers the fewest points, whole on the
// screen and clear of the panels. Its corner is in pixels from the chart's; nothing when there is
// no room.
[[nodiscard]] std::optional<glm::vec2> worldMapPlateSpot(const WorldMapScene& scene,
                                                         const WorldMapPlate& plate);

} // namespace dwe::app
