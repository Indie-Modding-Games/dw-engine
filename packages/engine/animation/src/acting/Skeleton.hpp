#pragma once

#include <CoreMath.hpp>
#include <ModelData.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::animation::acting {

using Pose = std::vector<assets::NodeTransform>;

// Where a joint is in model space, without its scale.
struct JointPlace {
  glm::vec3 position{0.0F};
  glm::quat rotation{1.0F, 0.0F, 0.0F, 0.0F};
};

// The part of the skin that one joint moves, in that joint's own space.
struct JointSkin {
  std::vector<glm::vec3> points;
};

// The nodes of a model as the acting reads them.
class Skeleton {
public:
  explicit Skeleton(const assets::ModelData& model);

  // The node called bone_NN.
  [[nodiscard]] std::optional<std::uint32_t> bone(std::uint32_t number) const;
  [[nodiscard]] std::optional<std::uint32_t> parent(std::uint32_t node) const {
    return model_->nodes[node].parent;
  }
  [[nodiscard]] std::span<const std::uint32_t> order() const { return model_->nodeOrder; }
  [[nodiscard]] std::size_t size() const { return model_->nodes.size(); }
  // The node and every one under it, one flag a node.
  [[nodiscard]] std::vector<bool> under(std::uint32_t node) const;
  // The skin points of a node, by its heaviest weight.
  [[nodiscard]] const JointSkin& skin(std::uint32_t node) const { return skins_[node]; }

  // Every node's place in model space.
  void place(const Pose& pose, std::span<JointPlace> places) const;
  // The low and high corners of the whole skin in a pose.
  [[nodiscard]] std::pair<glm::vec3, glm::vec3> box(std::span<const JointPlace> places) const;

private:
  const assets::ModelData* model_;
  std::vector<JointSkin> skins_;
};

} // namespace dwe::animation::acting
