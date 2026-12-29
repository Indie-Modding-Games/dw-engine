#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapLayerImages.hpp>
#include <MapLayeredTextures.hpp>

#include <map/MapLayeredPush.hpp>
#include <map/MapLayeredQuads.hpp>

#include <span>

namespace dwe::render {

// Whether the near planes of a map are already a mist that goes by.
[[nodiscard]] bool bringsMist(std::span<const assets::MapPlane> front);

// The haze over the far ground of a map in layers, made from the noise of its water. Who stands on
// the ground, and what covers them, stays clear.
class MapHaze {
public:
  void load(const assets::MapLayerImages& images, const MapLayeredTextures& textures);
  // Adds it over the ground in the window, `strength` of it, 0 to 1, after the map has moved for
  // `seconds`.
  void add(MapLayeredQuads& quads, const MapCamera& camera, double seconds, float strength) const;

private:
  glm::uvec4 pictures_{0};
  glm::vec2 mapSize_{1.0F};
  bool wanted_ = false;
};

} // namespace dwe::render
