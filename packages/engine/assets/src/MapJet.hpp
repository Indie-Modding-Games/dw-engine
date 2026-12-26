#pragma once

#include <CoreMath.hpp>

#include <cstddef>
#include <optional>

namespace dwe::assets {

// A jet of a fountain, computed and not painted: it rises from a nozzle and comes down round it.
// Places are background pixels.
struct MapJet {
  // The nozzle, and the row its water reaches.
  glm::vec2 from{0.0F};
  float top = 0.0F;
  // The radii of the rim it goes over on its way down, as wide and as high as it looks.
  std::optional<glm::vec2> lip{};
  // The middle and the radii of the ring it lands on.
  glm::vec2 to{0.0F};
  glm::vec2 lands{0.0F};
  // Lava, heavy and with a light of its own, and not water.
  bool lava = false;

  bool operator==(const MapJet&) const = default;
};

// How many a map may have.
inline constexpr std::size_t MaxMapJets = 16;

} // namespace dwe::assets
