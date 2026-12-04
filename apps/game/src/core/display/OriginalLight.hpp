#pragma once

#include <dwe/core/math.hpp>
#include <dwe/render/model_renderer.hpp>

#include <glm/vec3.hpp>

namespace dwe::app {

// A flat light as the original sets one: where it travels, in the original's axes, and its 8-bit
// colour, where 256 is full.
[[nodiscard]] inline render::DirectionalLight originalLight(glm::vec3 direction, float color) {
  constexpr float FullColor = 256.0F;
  return {.direction = core::fromOriginalAxes(direction), .color = glm::vec3{color / FullColor}};
}

} // namespace dwe::app
