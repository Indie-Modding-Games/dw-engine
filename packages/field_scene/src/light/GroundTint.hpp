#pragma once

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace dwe::app {

struct FieldCore;

struct GroundTint {
  glm::vec4 tint{1.0F};
  // render::ModelInstance::pale.
  float pale = 0.0F;
};

// What a model that stands here is multiplied by: the light of the ground under it on a renewed
// map (render::MapGroundLight), 1 on any other.
[[nodiscard]] GroundTint groundTint(const FieldCore& core, glm::vec3 feet);

} // namespace dwe::app
