#pragma once

#include <CoreMath.hpp>
#include <MapHours.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::assets {

// The living water of a map in layers (`water` in its layers.yaml,
// apps/docs/formats/map-layers.md). Its lengths are units of half a character; its places are
// background pixels.
inline constexpr float WaterUnit = 175.0F;

enum class MapWaterKind : std::uint8_t { Sea, Lake, River, Still };

// Something that stands in the water, with rings round it.
struct MapWaterStand {
  glm::vec2 position{0.0F};
  float radius = 0.0F;

  bool operator==(const MapWaterStand&) const = default;
};

// A stretch of shore the waves do not reach.
struct MapWaterCalm {
  glm::vec2 first{0.0F};
  glm::vec2 last{0.0F};

  bool operator==(const MapWaterCalm&) const = default;
};

struct MapWater {
  // The picture of the shore: red is how far the shore line is, green the climb on land and the
  // depth in the water, blue how far along the shore, alpha where the water is seen.
  std::string shore{};
  MapWaterKind kind = MapWaterKind::Still;
  // The height of the surface over the floor, in units.
  float level = 0.0F;
  // Units along the shore where blue is full.
  float along = 1.0F;
  std::uint32_t seed = 1;
  // Background pixels a second, in the middle of the map.
  glm::vec2 flow{0.0F};
  // Where the light of the sun or the moon lies on the water.
  std::optional<glm::vec2> glint{};
  std::vector<MapWaterStand> stands{};
  std::vector<MapWaterCalm> calm{};
  // The map without its water, the day's and what the other hours have: a sea is drawn over it.
  MapHourNames bed{};

  bool operator==(const MapWater&) const = default;
};

// What the shore picture's channels go up to, in units: the distance (from its lowest), the climb
// and the depth.
inline constexpr float ShoreLowest = -6.0F;
inline constexpr float ShoreRange = 14.0F;
inline constexpr float ShoreClimb = 6.0F;
inline constexpr float ShoreDepth = 3.0F;

} // namespace dwe::assets
