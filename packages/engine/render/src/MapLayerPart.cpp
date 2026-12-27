#include <MapLayerPart.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

namespace dwe::render {

glm::vec2 movedWith(const MapLayerPart& part, glm::vec2 pixel, glm::vec2 middle) {
  const glm::vec2 arm = pixel - middle;
  const float across = std::cos(part.turn);
  const float down = std::sin(part.turn);
  return middle + part.offset +
         glm::vec2{(arm.x * across) - (arm.y * down), (arm.x * down) + (arm.y * across)};
}

float floorDepth(const MapCamera& camera, glm::vec2 pixel, float otherwise) {
  constexpr float UnderFeet = -60.0F;
  const std::optional<glm::vec3> floor = camera.groundAt(pixel, UnderFeet);
  return floor ? std::clamp(camera.viewDepth(*floor), MapNearClip, MapFarClip) : otherwise;
}

} // namespace dwe::render
