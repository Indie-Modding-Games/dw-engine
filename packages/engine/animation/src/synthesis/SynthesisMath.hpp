#pragma once

#include <ModelData.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::animation::synthesis {

// A channel whose values all stay this close to the rest pose is left out; a scale this close to
// zero is not divided by.
inline constexpr float ScaleEpsilon = 1.0e-4F;

inline const glm::vec3 AxisX{1.0F, 0.0F, 0.0F};
inline const glm::vec3 AxisY{0.0F, 1.0F, 0.0F};
inline const glm::vec3 AxisZ{0.0F, 0.0F, 1.0F};
inline const glm::quat NoTurn{1.0F, 0.0F, 0.0F, 0.0F};

[[nodiscard]] inline float smooth(float t) {
  const float x = std::clamp(t, 0.0F, 1.0F);
  return x * x * (3.0F - (2.0F * x));
}

[[nodiscard]] inline glm::quat about(glm::vec3 axis, float degrees) {
  return glm::angleAxis(glm::radians(degrees), axis);
}

// Visits the nodes, the parents first: `visit(node, parentGlobal)` gives the node's local rotation
// (it may change the pose first) and the walk keeps the model-space rotation each node ends with.
template <class Visit>
void walkRotations(const assets::ModelData& model, Visit&& visit) {
  std::vector<glm::quat> global(model.nodes.size(), NoTurn);
  for (const std::uint32_t node : model.nodeOrder) {
    const std::optional<std::uint32_t> parent = model.nodes[node].parent;
    const glm::quat parentGlobal = parent ? global[*parent] : NoTurn;
    global[node] = parentGlobal * visit(node, parentGlobal);
  }
}

} // namespace dwe::animation::synthesis
