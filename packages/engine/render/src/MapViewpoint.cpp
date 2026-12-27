#include <MapViewpoint.hpp>

#include <cmath>

namespace dwe::render {

namespace {

constexpr glm::vec3 WorldUp{0.0F, 1.0F, 0.0F};

// GsSetRefView2 has no roll: the camera's "down" is the original's +Y. A camera looking straight up
// or down has no such direction; the original's maps never do, and then -Z is used so the matrix
// stays valid.
glm::mat4 lookAtWithoutRoll(glm::vec3 eye, glm::vec3 target) {
  const glm::vec3 forward = target - eye;
  const float horizontal = std::hypot(forward.x, forward.z);
  const glm::vec3 up =
      horizontal > 1e-4F * glm::length(forward) ? WorldUp : glm::vec3{0.0F, 0.0F, -1.0F};
  return glm::lookAt(eye, target, up);
}

} // namespace

MapViewpoint::MapViewpoint(const MapCameraDesc& desc)
    : desc_(desc), view_(lookAtWithoutRoll(desc.eye, desc.target)),
      inverseView_(glm::inverse(view_)) {}

float MapViewpoint::viewDepth(glm::vec3 world) const {
  return -(view_ * glm::vec4{world, 1.0F}).z;
}

std::optional<BackgroundPoint> MapViewpoint::projectToBackground(glm::vec3 world) const {
  const glm::vec4 view = view_ * glm::vec4{world, 1.0F};
  const float depth = -view.z;
  if (depth <= 0.0F) {
    return std::nullopt;
  }
  const glm::vec2 originalView{view.x, -view.y};
  return BackgroundPoint{
      .pixel = (desc_.focalLength * originalView / depth) + (desc_.backgroundSize * 0.5F),
      .viewDepth = depth,
  };
}

glm::mat3 MapViewpoint::groundToBackground() const {
  const glm::vec2 middle = desc_.backgroundSize * 0.5F;
  const auto column = [&](glm::vec4 view) {
    const glm::vec2 pixel = (desc_.focalLength * glm::vec2{view.x, -view.y}) - (middle * view.z);
    return glm::vec3{pixel, -view.z};
  };
  return {column(view_[0]), column(view_[2]), column(view_[3])};
}

std::optional<glm::vec3> MapViewpoint::groundAt(glm::vec2 pixel, float groundHeight) const {
  const glm::vec2 offset = (pixel - (desc_.backgroundSize * 0.5F)) / desc_.focalLength;
  const glm::vec3 viewDirection{offset.x, -offset.y, -1.0F};
  const glm::vec3 direction = glm::mat3{inverseView_} * viewDirection;
  if (std::abs(direction.y) < 1e-6F) {
    return std::nullopt;
  }
  const float distance = (groundHeight - desc_.eye.y) / direction.y;
  if (distance <= 0.0F) {
    return std::nullopt;
  }
  return desc_.eye + (direction * distance);
}

} // namespace dwe::render
