#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <optional>

namespace dwe::assets {
struct ModelData;
} // namespace dwe::assets

namespace dwe::app {

// The box of a model's upper half, in model space: what a mark over a prop must clear. The lower
// half stays out, where a painted ground shadow is wider than the thing itself.
struct PropCrown {
  glm::vec3 low{0.0F};
  glm::vec3 high{0.0F};

  // The four corners of its top, with the prop standing at `place`.
  [[nodiscard]] std::array<glm::vec3, 4> topAt(const glm::mat4& place) const;
};

// Nothing for a model without vertices.
[[nodiscard]] std::optional<PropCrown> crownOf(const assets::ModelData& model);

} // namespace dwe::app
