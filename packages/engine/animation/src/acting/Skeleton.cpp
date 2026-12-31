#include "acting/Skeleton.hpp"

#include <algorithm>
#include <format>
#include <iterator>

namespace dwe::animation::acting {

Skeleton::Skeleton(const assets::ModelData& model) : model_(&model), skins_(model.nodes.size()) {
  if (!model.skin) {
    return;
  }
  for (const assets::ModelPrimitive& primitive : model.primitives) {
    for (const assets::ModelVertex& vertex : primitive.vertices) {
      int heaviest = 0;
      for (int i = 1; i < 4; ++i) {
        heaviest = vertex.weights[i] > vertex.weights[heaviest] ? i : heaviest;
      }
      const std::uint16_t joint = vertex.joints[static_cast<std::size_t>(heaviest)];
      skins_[model.skin->joints[joint]].points.emplace_back(model.skin->inverseBindMatrices[joint] *
                                                            glm::vec4{vertex.position, 1.0F});
    }
  }
}

std::optional<std::uint32_t> Skeleton::bone(std::uint32_t number) const {
  const auto found =
      std::ranges::find(model_->nodes, std::format("bone_{:02}", number), &assets::ModelNode::name);
  if (found == model_->nodes.end()) {
    return std::nullopt;
  }
  return static_cast<std::uint32_t>(std::distance(model_->nodes.begin(), found));
}

std::vector<bool> Skeleton::under(std::uint32_t node) const {
  std::vector<bool> inside(size(), false);
  for (const std::uint32_t each : order()) {
    const auto up = parent(each);
    inside[each] = each == node || (up && inside[*up]);
  }
  return inside;
}

void Skeleton::place(const Pose& pose, std::span<JointPlace> places) const {
  for (const std::uint32_t node : order()) {
    const assets::NodeTransform& own = pose[node];
    const auto up = parent(node);
    if (!up) {
      places[node] = {.position = own.translation, .rotation = own.rotation};
      continue;
    }
    const JointPlace& from = places[*up];
    places[node] = {.position = from.position + (from.rotation * own.translation),
                    .rotation = glm::normalize(from.rotation * own.rotation)};
  }
}

std::pair<glm::vec3, glm::vec3> Skeleton::box(std::span<const JointPlace> places) const {
  glm::vec3 low{0.0F};
  glm::vec3 high{0.0F};
  bool first = true;
  for (std::size_t node = 0; node < skins_.size(); ++node) {
    for (const glm::vec3 point : skins_[node].points) {
      const glm::vec3 at = places[node].position + (places[node].rotation * point);
      low = first ? at : glm::min(low, at);
      high = first ? at : glm::max(high, at);
      first = false;
    }
  }
  return {low, high};
}

} // namespace dwe::animation::acting
