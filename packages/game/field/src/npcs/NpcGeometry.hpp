#pragma once

#include <CoreMath.hpp>
#include <NpcRoster.hpp>
#include <SceneComponents.hpp>

#include <array>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

// A move shorter than this along an axis does not move along it (map.c: entityCheckCollision zeroes
// the axis a cardinal facing does not move on).
inline constexpr float AxisEpsilon = 1e-4F;

[[nodiscard]] inline bool spansOverlap(float aMin, float aMax, float bMin, float bMax) {
  return aMax >= bMin && aMin <= bMax;
}

// map.c: entityCheckEntityCollision for any character but the player: after the step, an edge of
// its square on a side it moves toward lies inside the other's square.
[[nodiscard]] bool leadingEdgeInside(const GroundSquare& mover, glm::vec2 step,
                                     const GroundSquare& other);

// Turns `from` toward `to` by at most `step` radians, the short way.
[[nodiscard]] float turnNpcToward(float from, float to, float step);

// map.c: COLLISION_GRACE_ROTATION tries the four cardinal facings from the nearest to the middle of
// the eighth of a turn the NPC faces to the farthest.
[[nodiscard]] std::array<float, 4> graceFacings(float yaw);

[[nodiscard]] inline GroundSquare squareOf(const scene::World& world, const NpcOnMap& npc) {
  return {.centre = ground(world.registry().get<scene::Transform>(npc.entity).position),
          .half = npc.half};
}

} // namespace dwe::game::field
