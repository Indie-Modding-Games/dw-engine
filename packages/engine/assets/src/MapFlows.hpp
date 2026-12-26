#pragma once

#include <CoreMath.hpp>
#include <MapHours.hpp>
#include <MapTie.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace dwe::assets {

// The painted water of a map in layers that falls or turns (`flows` in its layers.yaml,
// apps/docs/formats/map-layers.md). Its places and lengths are background pixels.
inline constexpr std::size_t MaxMapFlows = 16;
// How much light green can hold in the picture of the flows.
inline constexpr float FlowLight = 2.0F;

// A pool that turns, seen at a slant: the middle of its rim, how far the rim is across and down,
// and where the bottom of its funnel is seen.
struct MapWhirl {
  glm::vec2 centre{0.0F};
  glm::vec2 radius{1.0F};
  glm::vec2 eye{0.0F};

  bool operator==(const MapWhirl&) const = default;
};

struct MapFlow {
  // The water of a fall unrolled: along the picture is the way it goes, and its end meets its
  // beginning; down it is across the fall. A whirl has none.
  MapHourNames picture{};
  glm::vec2 position{0.0F};
  glm::vec2 size{0.0F};
  // Pixels a second down a fall, turns a second of the rim of a whirl: clockwise, or back when
  // under 0.
  float speed = 0.0F;
  // How many pixels of a fall its picture is long.
  float length = 1.0F;
  std::optional<MapWhirl> whirl{};
  MapTie tie{};

  bool operator==(const MapFlow&) const = default;
};

struct MapFlows {
  // Red is where the water that flows is seen; green, times FlowLight, how light it is there.
  std::string mask{};
  std::vector<MapFlow> list{};

  bool operator==(const MapFlows&) const = default;
};

} // namespace dwe::assets
