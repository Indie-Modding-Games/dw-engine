#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapLayers.hpp>

#include <map/MapLayeredQuads.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace dwe::render {

// A firefly, a speck of dust or a leaf in the air, where it is at one moment.
struct LayeredPoint {
  glm::vec2 pixel{0.0F};
  // Half its width and its height, and how it is turned.
  glm::vec2 half{0.0F};
  float angle = 0.0F;
  // 0 to 1 as it comes and goes.
  float opacity = 0.0F;
};

// The point `index` of a group after `seconds`: the same for everybody at the same time.
[[nodiscard]] LayeredPoint pointAt(const assets::MapPoints& points, std::int32_t index,
                                   double seconds);

// The loose points of a map in layers, drawn without a picture (map_layers.slang, LayerPoint).
class MapLayeredPoints {
public:
  void load(std::span<const assets::MapPoints> points) {
    points_.assign(points.begin(), points.end());
  }
  void release() { points_.clear(); }
  void add(MapLayeredQuads& quads, const MapCamera& camera, const assets::PerHour<float>& hours,
           double seconds, float shade) const;

private:
  std::vector<assets::MapPoints> points_;
};

} // namespace dwe::render
