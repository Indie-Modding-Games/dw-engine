#pragma once

#include <ScreenSettings.hpp>

#include <string>

#include "world_map/WorldMapFriends.hpp"
#include "world_map/WorldMapNames.hpp"
#include "world_map/WorldMapPlate.hpp"
#include "world_map/WorldMapTour.hpp"

namespace dwe::app {

// What the world map's document is told of, one frame.
struct WorldMapScene {
  const WorldMapTour& tour;
  const WorldMapFriends& friends;
  const WorldMapWriting& writing;
  // The skin's size of the names (WorldMapSkin).
  float textSize = 1.0F;
  // The species of the player's partner.
  const std::string& partner;
  // Since the map opened, or since the player went back to himself.
  float seconds = 0.0F;
  // The player's plate and the panels over the map.
  const WorldMapPlateRoom& plateRoom;
};

// The card of what is chosen, with its exits.
[[nodiscard]] screens::ScreenSettings worldMapCard(const WorldMapScene& scene);
// The names the document measures and reads out when the map opens.
[[nodiscard]] screens::ScreenSettings worldMapNamesToMeasure(const game::world_chart::Visit& visit);
// The level, the route, the filters, the search and the legend.
[[nodiscard]] screens::ScreenSettings worldMapPanels(const WorldMapScene& scene);

} // namespace dwe::app
