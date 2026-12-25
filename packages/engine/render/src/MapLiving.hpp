#pragma once

#include <MapFacings.hpp>
#include <MapLayeredTextures.hpp>
#include <MapLayersLook.hpp>
#include <MapSwitches.hpp>
#include <WaveArrivals.hpp>

namespace dwe::render {

// What the game tells the maps in layers, whichever map is shown, and what they tell it.
struct MapLiving {
  explicit MapLiving(Renderer& renderer) : coming(renderer) {}

  // What they may do.
  MapLayersLook look;
  // How the lamps and pieces that follow the story know it.
  MapSwitches switches;
  // The pieces that face where the story says.
  MapFacings facings;
  // The waves that reached the shown map's shore at the last MapRenderer::update().
  WaveArrivals waves;
  // The pictures of the map being changed to, uploaded while the one shown fades out: the next
  // MapRenderer::setMap() takes them, so they must be of its map.
  MapLayeredTextures coming;
};

} // namespace dwe::render
