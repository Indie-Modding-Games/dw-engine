#pragma once

#include <map>
#include <string>
#include <vector>

#include "world_map/WorldMapInk.hpp"
#include "world_map/WorldMapPicture.hpp"

namespace dwe::app {

// The zones' outlines and the points of the lands, zones and places, which swell and glow little by
// little as the player looks at them.
class WorldMapPoints {
public:
  // The outline of the zone he looks at, under the roads' way and the points.
  void drawOutlines(const WorldMapPicture& picture, WorldMapInk& ink);
  void draw(const WorldMapPicture& picture, WorldMapInk& ink);
  void clear();

private:
  using Amounts = std::map<std::string, float, std::less<>>;

  void drawFill(const WorldMapPicture& picture, const game::world_chart::Zone& zone,
                glm::vec4 color, WorldMapInk& ink);
  void drawStops(const WorldMapPicture& picture, WorldMapInk& ink);

  Amounts swell_;
  Amounts glow_;
  // Each zone's outlines as triangles, in chart units, made when they first glow.
  std::map<std::string, std::vector<glm::vec2>, std::less<>> fills_;
};

} // namespace dwe::app
