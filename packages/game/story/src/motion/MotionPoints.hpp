#pragma once

#include <CoreMath.hpp>

#include <cstdint>

// The places and axes the story's move orders name, in the original's axes, turned into world
// space.
namespace dwe::game::story::motion {

// A point of the original's ground (x, z) in world space, at the height `y`.
inline glm::vec3 groundPoint(std::int64_t x, std::int64_t z, float y) {
  const glm::vec3 world =
      core::fromOriginalAxes({static_cast<float>(x), 0.0F, static_cast<float>(z)});
  return {world.x, y, world.z};
}

// The world axis and sign of the original's axis (0 x, 1 y, 2 z).
inline glm::vec3 worldAxis(std::int64_t axis) {
  constexpr std::int64_t AxisY = 1;
  constexpr std::int64_t AxisZ = 2;
  if (axis == AxisY) {
    return {0.0F, 1.0F, 0.0F};
  }
  if (axis == AxisZ) {
    return {0.0F, 0.0F, 1.0F};
  }
  return {1.0F, 0.0F, 0.0F};
}

} // namespace dwe::game::story::motion
