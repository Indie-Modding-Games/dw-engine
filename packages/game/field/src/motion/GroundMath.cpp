#include "motion/GroundMath.hpp"

#include <dwe/assets/map_document.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

#include "motion/CollisionGrace.hpp"

namespace dwe::game::field {

namespace {

std::int32_t wrapRotation(std::int32_t rotation) {
  return ((rotation % core::OriginalAnglePerTurn) + core::OriginalAnglePerTurn) %
         core::OriginalAnglePerTurn;
}

} // namespace

float turnToward(float from, float to, float step) {
  const float delta = std::remainder(to - from, Turn);
  if (step <= 0.0F || std::abs(delta) <= step) {
    return std::remainder(from + delta, Turn);
  }
  return std::remainder(from + std::copysign(step, delta), Turn);
}

Grace collisionGrace(float yaw, float distance, const std::function<bool(glm::vec2)>& blocked) {
  const std::int32_t from = assets::yawToOriginal(yaw);
  std::vector<glm::vec2> sides;
  for (const std::int32_t rotation : GraceRotations.at(static_cast<std::size_t>(from / 512))) {
    const glm::vec2 cardinal =
        glm::round(ground(assets::forwardOfYaw(assets::yawFromOriginal(rotation))));
    if (blocked(cardinal * distance)) {
      sides.push_back(cardinal);
      continue;
    }
    const std::int32_t clockwise = wrapRotation(from - rotation);
    const std::int32_t counter = wrapRotation(rotation - from);
    const std::int32_t turned = clockwise < counter ? from - std::min(clockwise, GraceTurn)
                                                    : from + std::min(counter, GraceTurn);
    const float turnedYaw = assets::yawFromOriginal(wrapRotation(turned));
    glm::vec2 step = still(ground(assets::forwardOfYaw(turnedYaw)) * distance);
    for (const glm::vec2 side : sides) {
      const float toward = glm::dot(step, side);
      if (toward > 0.0F) {
        step -= side * toward;
      }
    }
    return {.yaw = turnedYaw, .step = step};
  }
  return {.yaw = assets::yawFromOriginal(wrapRotation(from + StuckTurn)), .step = {}};
}

} // namespace dwe::game::field
