#include "map/PropCrown.hpp"

#include <ModelData.hpp>

#include <glm/common.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <limits>
#include <numeric>

namespace dwe::app {

std::optional<PropCrown> crownOf(const assets::ModelData& model) {
  constexpr float Unset = std::numeric_limits<float>::max();
  float bottom = Unset;
  float top = -Unset;
  for (const assets::ModelPrimitive& primitive : model.primitives) {
    for (const assets::ModelVertex& vertex : primitive.vertices) {
      bottom = std::min(bottom, vertex.position.y);
      top = std::max(top, vertex.position.y);
    }
  }
  if (top < bottom) {
    return std::nullopt;
  }
  const float middle = std::midpoint(bottom, top);
  PropCrown crown{.low = glm::vec3{Unset}, .high = glm::vec3{-Unset}};
  for (const assets::ModelPrimitive& primitive : model.primitives) {
    for (const assets::ModelVertex& vertex : primitive.vertices) {
      if (vertex.position.y >= middle) {
        crown.low = glm::min(crown.low, vertex.position);
        crown.high = glm::max(crown.high, vertex.position);
      }
    }
  }
  return crown;
}

std::array<glm::vec3, 4> PropCrown::topAt(const glm::mat4& place) const {
  const auto corner = [&](float x, float z) {
    return glm::vec3{place * glm::vec4{x, high.y, z, 1.0F}};
  };
  return {corner(low.x, low.z), corner(high.x, low.z), corner(low.x, high.z),
          corner(high.x, high.z)};
}

} // namespace dwe::app
