#pragma once

#include <dwe/core/math.hpp>
#include <dwe/game/field/partner_follow.hpp>

#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>

namespace dwe::game::field {

inline constexpr float Turn = 2.0F * std::numbers::pi_v<float>;
// A move that makes less than this fraction of its distance counts as stuck.
inline constexpr float StuckFraction = 0.1F;
// Click-to-move gives up on a waypoint after pushing against a wall this long.
inline constexpr float PathStallSeconds = 0.5F;

inline glm::vec2 ground(glm::vec3 v) {
  return {v.x, v.z};
}

inline float groundDistance(glm::vec3 a, glm::vec3 b) {
  return glm::length(ground(a) - ground(b));
}

// Turns `from` toward `to` by at most `step` radians (any step when step <= 0), the short way.
float turnToward(float from, float to, float step);

// A step's components too short to move the original's integer position are none (map.c:
// entityCheckCollision zeroes the cross component of a cardinal step the same way).
inline glm::vec2 still(glm::vec2 step) {
  constexpr float Still = 0.5F;
  return {std::abs(step.x) < Still ? 0.0F : step.x, std::abs(step.y) < Still ? 0.0F : step.y};
}

// map.c: collisionGrace: the four cardinal rotations in COLLISION_GRACE_ROTATION's order for the
// eighth of a turn the character faces; the first one whose step ahead is free (`blocked` says
// whether a step collides) turns it toward that one, 0x50 a frame at most, and the blocked ones
// before it cancel the step's part toward them (animFlag 8 << rotation / 1024, anim.c:
// applyRootMomentum). With none free it turns 32 and stands. The step is `distance` along the new
// facing, less the cancelled parts.
struct Grace {
  float yaw = 0.0F;
  glm::vec2 step{};
};

Grace collisionGrace(float yaw, float distance, const std::function<bool(glm::vec2)>& blocked);

// The original's ground point of a world position, and back (core::fromOriginalAxes).
inline OriginalPoint originalPointOf(glm::vec3 world) {
  return {.x = static_cast<std::int32_t>(std::lround(world.x)),
          .z = static_cast<std::int32_t>(std::lround(-world.z))};
}

inline glm::vec3 worldPointOf(OriginalPoint point, float height) {
  return {static_cast<float>(point.x), height, -static_cast<float>(point.z)};
}

} // namespace dwe::game::field
