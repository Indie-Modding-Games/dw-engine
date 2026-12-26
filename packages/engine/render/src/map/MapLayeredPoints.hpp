#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapLayers.hpp>

#include <map/MapLayeredQuads.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

// A firefly, a speck of dust, a leaf in the air or a drop of water, where it is at one moment.
struct LayeredPoint {
  glm::vec2 pixel{0.0F};
  // Half its width and its height, and how it is turned.
  glm::vec2 half{0.0F};
  float angle = 0.0F;
  // 0 to 1 as it comes and goes.
  float opacity = 0.0F;
  // How much of it is empty inside, 0 to 1: a ring.
  float hollow = 0.0F;
  // Its own, for what the light of the hour does not change; an alpha of 0 adds it.
  std::optional<glm::vec4> colour{};
};

// A number from 0 to 1 that is always the same for the same three.
[[nodiscard]] double chanceOf(std::int64_t index, std::int64_t round, std::uint32_t which);

// Adds a point at a view depth; `look` has what all its corners share, its colour, light, flags and
// opacity.
void addPoint(MapLayeredQuads& quads, const MapCamera& camera, const LayeredPoint& point,
              float depth, LayeredVertex look);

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
