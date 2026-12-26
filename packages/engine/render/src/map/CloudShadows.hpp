#pragma once

#include <CoreMath.hpp>
#include <MapLayerImages.hpp>
#include <MapLayeredTextures.hpp>

#include <map/MapLayeredPlanes.hpp>
#include <map/MapLayeredQuads.hpp>

namespace dwe::render {

// The shadows of the clouds over the ground of a map in layers, made from the noise of its water.
class CloudShadows {
public:
  void load(const assets::MapLayerImages& images, const MapLayeredTextures& textures);
  // Adds them over a region, `strength` of them, 0 to 1, after the map has moved for `seconds`.
  void add(MapLayeredQuads& quads, const LayeredRegion& region, double seconds,
           float strength) const;

private:
  glm::uvec4 pictures_{0};
  glm::vec2 mapSize_{1.0F};
  // Pixels a second: they go the way of the clouds in the map's sky.
  glm::dvec2 drift_{0.0};
};

} // namespace dwe::render
