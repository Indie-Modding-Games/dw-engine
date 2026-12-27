#pragma once

#include <CoreMath.hpp>

#include <array>
#include <cstddef>
#include <optional>

namespace dwe::render {

// A character the map must not hide: where it stands and how large it is, in world units.
struct MapStander {
  glm::vec3 feet{0.0F};
  float width = 0.0F;
  float height = 0.0F;
};

// The player and the partner, each always in its place; nothing for one that is not on the map.
inline constexpr std::size_t MaxMapStanders = 2;
using MapStanders = std::array<std::optional<MapStander>, MaxMapStanders>;

} // namespace dwe::render
