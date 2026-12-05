#include "npcs/NpcGeometry.hpp"

#include <NpcValues.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace dwe::game::field {

bool leadingEdgeInside(const GroundSquare& mover, glm::vec2 step, const GroundSquare& other) {
  const glm::vec2 centre = mover.centre + step;
  const float half = mover.half;
  const glm::vec2 low = other.centre - glm::vec2{other.half};
  const glm::vec2 high = other.centre + glm::vec2{other.half};
  const bool acrossZ = spansOverlap(centre.y - half, centre.y + half, low.y, high.y);
  const bool acrossX = spansOverlap(centre.x - half, centre.x + half, low.x, high.x);
  const auto inside = [](float edge, float min, float max) { return edge >= min && edge <= max; };
  if (step.x < -AxisEpsilon && acrossZ && inside(centre.x - half, low.x, high.x)) {
    return true;
  }
  if (step.x > AxisEpsilon && acrossZ && inside(centre.x + half, low.x, high.x)) {
    return true;
  }
  if (step.y < -AxisEpsilon && acrossX && inside(centre.y - half, low.y, high.y)) {
    return true;
  }
  return step.y > AxisEpsilon && acrossX && inside(centre.y + half, low.y, high.y);
}

float turnNpcToward(float from, float to, float step) {
  const float delta = std::remainder(to - from, Turn);
  if (std::abs(delta) <= step) {
    return std::remainder(from + delta, Turn);
  }
  return std::remainder(from + std::copysign(step, delta), Turn);
}

std::array<float, 4> graceFacings(float yaw) {
  const float eighth = Turn / 8.0F;
  const float middle = (std::floor(yaw / eighth) + 0.5F) * eighth;
  std::array<float, 4> facings{0.0F, Turn / 4.0F, Turn / 2.0F, 3.0F * Turn / 4.0F};
  std::ranges::sort(facings, {}, [middle](float facing) {
    return std::abs(std::remainder(facing - middle, Turn));
  });
  return facings;
}

bool squaresOverlap(const GroundSquare& a, const GroundSquare& b, float slack) {
  // map.c: entityIsInEntity: the two radii's squares meet on x and on z, edges touching included.
  const float reach = a.half + b.half - slack;
  return std::abs(a.centre.x - b.centre.x) <= reach && std::abs(a.centre.y - b.centre.y) <= reach;
}

bool leadingEdgesTouch(const GroundSquare& moved, glm::vec2 step, const GroundSquare& other) {
  // map.c: isRectInRect: an edge touches when it meets the other's square, edges included.
  const glm::vec2 low = moved.centre - glm::vec2{moved.half};
  const glm::vec2 high = moved.centre + glm::vec2{moved.half};
  const glm::vec2 otherLow = other.centre - glm::vec2{other.half};
  const glm::vec2 otherHigh = other.centre + glm::vec2{other.half};
  const auto meets = [&](glm::vec2 from, glm::vec2 to) {
    return from.x <= otherHigh.x && to.x >= otherLow.x && from.y <= otherHigh.y &&
           to.y >= otherLow.y;
  };
  const float x = std::trunc(step.x);
  const float z = std::trunc(step.y);
  return (x < 0.0F && meets(low, {low.x, high.y})) || (x > 0.0F && meets({high.x, low.y}, high)) ||
         (z < 0.0F && meets(low, {high.x, low.y})) || (z > 0.0F && meets({low.x, high.y}, high));
}

} // namespace dwe::game::field
