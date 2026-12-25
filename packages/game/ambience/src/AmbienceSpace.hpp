#pragma once

#include <AmbienceTypes.hpp>

#include <glm/vec2.hpp>

#include <span>

namespace dwe::game::ambience {

// How a place sounds from somewhere: its volume by distance, 0 to 1, and its side, -1 (left) to 1.
struct PlaceHeard {
  float level = 0.0F;
  float pan = 0.0F;
};

// The point of a line nearest to another.
[[nodiscard]] glm::vec2 nearestPoint(std::span<const glm::vec2> line, glm::vec2 to);

// Full at the place, silent from the radius on, soft at both ends. The side follows how far to a
// side the place is against its distance, up to the mix's share.
[[nodiscard]] PlaceHeard heardFrom(std::span<const glm::vec2> line, float radius,
                                   glm::vec2 listener, const AmbienceMix& mix);

} // namespace dwe::game::ambience
