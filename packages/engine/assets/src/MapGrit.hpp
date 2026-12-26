#pragma once

#include <CoreMath.hpp>

#include <cstddef>
#include <cstdint>

namespace dwe::assets {

enum class MapGritKind : std::uint8_t { Sand, Pebbles };

// A crack or a ledge that lets a little sand or a few stones go now and then. Places and lengths
// are background pixels.
struct MapGrit {
  MapGritKind kind = MapGritKind::Sand;
  // Where it comes loose, how far below it lands, and how wide the crack is.
  glm::vec2 from{0.0F};
  float falls = 0.0F;
  float width = 6.0F;

  bool operator==(const MapGrit&) const = default;
};

// How many a map may have.
inline constexpr std::size_t MaxMapGrit = 6;

} // namespace dwe::assets
