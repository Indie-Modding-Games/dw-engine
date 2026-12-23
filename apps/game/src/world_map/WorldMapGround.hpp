#pragma once

#include <span>
#include <string>
#include <vector>

#include "world_map/WorldMapArt.hpp"
#include "world_map/WorldMapInk.hpp"
#include "world_map/WorldMapMist.hpp"
#include "world_map/WorldMapPicture.hpp"

namespace dwe::app {

// The pictures the map cannot open without.
[[nodiscard]] std::vector<std::string>
worldMapFirstImages(std::span<const game::world_chart::Picture> pictures);

// The open sea under everything, which needs no picture.
void drawWorldMapSea(const game::world_chart::View& view, WorldMapInk& ink);

// What lies under everything else: the sea, the pictures of the chart with their detail and the
// clouds. A picture may bring `<image>_sea`, the mask of its water, and `<image>_clouds`, drawn
// over it from afar.
void drawWorldMapGround(const WorldMapPicture& picture, WorldMapArt& art, WorldMapInk& ink);
// The mist over the zones nobody has walked yet, and over the roads that go into it.
void drawWorldMapMist(const game::world_chart::View& view, const WorldMapMist& mist,
                      WorldMapArt& art, WorldMapInk& ink);

} // namespace dwe::app
