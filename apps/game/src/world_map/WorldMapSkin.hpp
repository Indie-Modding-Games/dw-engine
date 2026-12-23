#pragma once

#include <optional>
#include <string_view>

#include "world_map/WorldMapPicture.hpp"

namespace dwe::app {

// What the skin says of how the game draws the world map (world_map.look).
struct WorldMapSkin {
  WorldMapLook look;
  // The size of the names over the common one.
  float textSize = 1.0F;
};

// Nothing when the report is not five colours, saturation, contrast and a size.
[[nodiscard]] std::optional<WorldMapSkin> worldMapSkinOf(std::string_view report);

} // namespace dwe::app
