#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace dwe::app {

struct FieldCore;

struct GroundTint {
  glm::vec4 tint{1.0F};
  // render::ModelInstance::pale.
  float pale = 0.0F;
  // render::ModelInstance::rim.
  glm::vec2 rim{0.0F};
};

// What a model that stands here is multiplied by: the light of the ground under it on a renewed
// map (render::MapGroundLight), 1 on any other.
[[nodiscard]] GroundTint groundTint(const FieldCore& core, glm::vec3 feet);

// The same for a character, which the night also turns darker and bluer, with the moon on its
// edges, on a map that is lit by the clock.
[[nodiscard]] GroundTint characterTint(const FieldCore& core, glm::vec3 feet);

} // namespace dwe::app
