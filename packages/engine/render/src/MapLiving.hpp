#pragma once

#include <MapDayLight.hpp>
#include <MapFacings.hpp>
#include <MapGroundLight.hpp>
#include <MapLayeredTextures.hpp>
#include <MapLayersLook.hpp>
#include <MapStander.hpp>
#include <MapSwitches.hpp>
#include <WaveArrivals.hpp>

#include <optional>

namespace dwe::render {

// What the game tells the maps in layers, whichever map is shown, and what they tell it.
struct MapLiving {
  explicit MapLiving(Renderer& renderer) : coming(renderer) {}

  // What they may do.
  MapLayersLook look;
  // The light of the moment, for a map that is lit little by little (MapSceneData::relights); none
  // shows the hour its palette is at, with every lamp as it was painted.
  std::optional<MapDayLight> light;
  [[nodiscard]] const MapDayLight* shownLight() const {
    return look.living && light ? &*light : nullptr;
  }
  // Who must be seen through the pieces in front of them, this frame.
  MapStanders standers{};
  // How the lamps and pieces that follow the story know it.
  MapSwitches switches;
  // The pieces that face where the story says.
  MapFacings facings;
  // The waves that reached the shown map's shore at the last MapRenderer::update().
  WaveArrivals waves;
  // How lit the ground of the shown map is (MapHdScenery::groundLight).
  MapGroundLight ground;
  // The pictures of the map being changed to, uploaded while the one shown fades out: the next
  // MapRenderer::setMap() takes them, so they must be of its map.
  MapLayeredTextures coming;
};

} // namespace dwe::render
