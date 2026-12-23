#pragma once

#include <glm/vec2.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "world_map/WorldMapScene.hpp"

namespace dwe::app {

// In pixels of a 1920 x 1080 screen: how tall a player's mark stands over his spot.
inline constexpr float WorldMapMarkHeight = 80.0F;
// How long the player's plate says it whole.
inline constexpr float WorldMapPlateSeconds = 3.2F;

// Where the player is at this level.
[[nodiscard]] glm::vec2 worldMapSpot(const WorldMapScene& scene);
// The id of that point: his land, his zone or his place.
[[nodiscard]] std::string worldMapHereId(const WorldMapScene& scene);
// Where the point with this id is, when this level shows it.
[[nodiscard]] std::optional<glm::vec2> worldMapSpotOf(const WorldMapScene& scene,
                                                      std::string_view id);
// A point of the chart in pixels from its corner (world_map.pan_x).
[[nodiscard]] glm::vec2 worldMapPixel(const WorldMapScene& scene, glm::vec2 at);
// Where a name or a plate shows whole, in the same pixels: some skins put a frame round the screen.
[[nodiscard]] game::world_chart::Box worldMapSight(const WorldMapScene& scene);
// The panels over the map, in the same pixels.
[[nodiscard]] std::vector<game::world_chart::Box> worldMapCovers(const WorldMapScene& scene);
// The same for a player of a co-op game, beside the others on his spot.
[[nodiscard]] glm::vec2 worldMapPixel(const WorldMapScene& scene,
                                      const WorldMapFriends::Spot& spot);

} // namespace dwe::app
