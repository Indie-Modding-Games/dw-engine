#pragma once

#include <AssetsPartnerClips.hpp>
#include <CoreError.hpp>
#include <ModelData.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <vector>

namespace dwe::animation::synthesis {

// The model's joints and nodes, and what a skeleton's numbers are.
struct Skeleton {
  const assets::ModelData* model = nullptr;
  // The model's joints (its skin's): skeletonOf takes only a model with a skin.
  std::span<const std::uint32_t> skinJoints;
  std::vector<assets::NodeTransform> rest;
  std::vector<glm::quat> restGlobal;
  // The node of the skin's joint 0 (the root, whose translation is the movement) and of joint 1
  // (the hips), when the skin has them.
  std::optional<std::uint32_t> root;
  std::optional<std::uint32_t> hips;
  float hipsHeight = 0.0F;

  [[nodiscard]] std::size_t joints() const { return skinJoints.size(); }
  [[nodiscard]] std::uint32_t nodeOf(std::uint32_t joint) const { return skinJoints[joint]; }
  [[nodiscard]] std::optional<std::uint32_t> jointOf(std::uint32_t node) const;
};

[[nodiscard]] Skeleton skeletonOf(const assets::ModelData& model, const assets::ModelSkin& skin);

// Every node's rotation in model space.
[[nodiscard]] std::vector<glm::quat> globalRotations(const assets::ModelData& model,
                                                     std::span<const assets::NodeTransform> pose);

// Fails when a joint of the recipe is not in the model's or the donor's skin.
[[nodiscard]] core::Result<void> checkRecipe(const Skeleton& target, const Skeleton& donor,
                                             const assets::PartnerClipRecipe& recipe);

// Donor joint -> this model's joint, for the effects' points: the joint mapped to it, else the
// one mapped to its nearest mapped ancestor, else the root.
[[nodiscard]] std::map<std::int32_t, std::int32_t>
effectJointsOf(const Skeleton& donor, const assets::PartnerClipRecipe& recipe);

} // namespace dwe::animation::synthesis
