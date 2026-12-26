#include "AmbienceSpace.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace dwe::game::ambience {

glm::vec2 nearestPoint(std::span<const glm::vec2> line, glm::vec2 to) {
  if (line.empty()) {
    return to;
  }
  glm::vec2 best = line.front();
  for (std::size_t i = 1; i < line.size(); ++i) {
    const glm::vec2 along = line[i] - line[i - 1];
    const float length = glm::dot(along, along);
    const float share =
        length > 0.0F ? std::clamp(glm::dot(to - line[i - 1], along) / length, 0.0F, 1.0F) : 0.0F;
    const glm::vec2 point = line[i - 1] + (along * share);
    if (glm::distance(point, to) < glm::distance(best, to)) {
      best = point;
    }
  }
  return best;
}

PlaceHeard heardFrom(std::span<const glm::vec2> line, float radius, glm::vec2 listener,
                     const AmbienceMix& mix) {
  const glm::vec2 offset = nearestPoint(line, listener) - listener;
  const float distance = glm::length(offset);
  const float near = 1.0F - std::clamp(distance / radius, 0.0F, 1.0F);
  return {.level = near * near * (3.0F - (2.0F * near)),
          .pan = mix.side * offset.x / std::hypot(distance, mix.sideReach)};
}

} // namespace dwe::game::ambience
