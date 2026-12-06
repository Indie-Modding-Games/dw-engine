#include "synthesis/SynthesisSkeleton.hpp"

#include <AnimationClipSampling.hpp>

#include <algorithm>
#include <format>
#include <string_view>

namespace dwe::animation::synthesis {

using assets::BoneGroups;
using assets::ModelData;
using assets::NodeTransform;
using assets::PartnerClipRecipe;

namespace {

std::vector<NodeTransform> restOf(const ModelData& model) {
  std::vector<NodeTransform> pose(model.nodes.size());
  restPose(model, pose);
  return pose;
}

// Every node's position in model space.
std::vector<glm::vec3> globalPositions(const ModelData& model,
                                       std::span<const NodeTransform> pose) {
  std::vector<glm::vec3> out(model.nodes.size(), glm::vec3{0.0F});
  const std::vector<glm::quat> rotations = globalRotations(model, pose);
  for (const std::uint32_t node : model.nodeOrder) {
    const std::optional<std::uint32_t> parent = model.nodes[node].parent;
    out[node] = parent ? out[*parent] + (rotations[*parent] * pose[node].translation)
                       : pose[node].translation;
  }
  return out;
}

core::Result<void> checkJoint(const Skeleton& skeleton, std::uint32_t joint,
                              std::string_view whose) {
  if (joint >= skeleton.joints()) {
    return core::fail(
        std::format("{} has no joint {} (its skin has {})", whose, joint, skeleton.joints()));
  }
  return {};
}

// Every joint a recipe's bone groups name.
std::vector<std::uint32_t> groupJoints(const BoneGroups& groups) {
  std::vector<std::uint32_t> all{groups.body};
  for (const auto* list :
       {&groups.head, &groups.leftArm, &groups.rightArm, &groups.leftLeg, &groups.rightLeg}) {
    all.insert(all.end(), list->begin(), list->end());
  }
  if (groups.spin) {
    all.insert(all.end(), groups.spin->joints.begin(), groups.spin->joints.end());
  }
  return all;
}

} // namespace

std::optional<std::uint32_t> Skeleton::jointOf(std::uint32_t node) const {
  const auto found = std::ranges::find(skinJoints, node);
  if (found == skinJoints.end()) {
    return std::nullopt;
  }
  return static_cast<std::uint32_t>(found - skinJoints.begin());
}

Skeleton skeletonOf(const ModelData& model, const assets::ModelSkin& skin) {
  Skeleton out{.model = &model,
               .skinJoints = skin.joints,
               .rest = restOf(model),
               .restGlobal = {},
               .root = std::nullopt,
               .hips = std::nullopt,
               .hipsHeight = 0.0F};
  out.restGlobal = globalRotations(model, out.rest);
  if (out.joints() > 0) {
    out.root = out.nodeOf(0);
  }
  if (out.joints() > 1) {
    out.hips = out.nodeOf(1);
    out.hipsHeight = globalPositions(model, out.rest)[*out.hips].y;
  }
  return out;
}

std::vector<glm::quat> globalRotations(const ModelData& model,
                                       std::span<const NodeTransform> pose) {
  std::vector<glm::quat> out(model.nodes.size(), glm::quat{1.0F, 0.0F, 0.0F, 0.0F});
  for (const std::uint32_t node : model.nodeOrder) {
    const std::optional<std::uint32_t> parent = model.nodes[node].parent;
    out[node] = parent ? out[*parent] * pose[node].rotation : pose[node].rotation;
  }
  return out;
}

core::Result<void> checkRecipe(const Skeleton& target, const Skeleton& donor,
                               const PartnerClipRecipe& recipe) {
  if (recipe.sameBones && target.joints() != donor.joints()) {
    return core::fail(std::format("bones: same, but the model has {} joints and the donor {}",
                                  target.joints(), donor.joints()));
  }
  for (const auto& [joint, donorJoint] : recipe.bones) {
    if (auto ok = checkJoint(target, joint, "the model"); !ok) {
      return ok;
    }
    if (auto ok = checkJoint(donor, donorJoint, "the donor"); !ok) {
      return ok;
    }
  }
  if (!recipe.groups) {
    return {};
  }
  for (const std::uint32_t joint : groupJoints(*recipe.groups)) {
    if (auto ok = checkJoint(target, joint, "the model"); !ok) {
      return ok;
    }
  }
  return {};
}

std::map<std::int32_t, std::int32_t> effectJointsOf(const Skeleton& donor,
                                                    const PartnerClipRecipe& recipe) {
  std::map<std::int32_t, std::int32_t> out;
  if (recipe.sameBones) {
    return out;
  }
  std::map<std::uint32_t, std::uint32_t> mappedTo;
  for (const auto& [joint, donorJoint] : recipe.bones) {
    mappedTo.try_emplace(donorJoint, joint);
  }
  for (std::uint32_t donorJoint = 0; donorJoint < donor.joints(); ++donorJoint) {
    std::optional<std::uint32_t> walk = donorJoint;
    std::uint32_t joint = 0;
    while (walk) {
      if (const auto found = mappedTo.find(*walk); found != mappedTo.end()) {
        joint = found->second;
        break;
      }
      const std::optional<std::uint32_t> parent = donor.model->nodes[donor.nodeOf(*walk)].parent;
      walk = parent ? donor.jointOf(*parent) : std::nullopt;
    }
    if (joint != donorJoint) {
      out.emplace(static_cast<std::int32_t>(donorJoint), static_cast<std::int32_t>(joint));
    }
  }
  return out;
}

} // namespace dwe::animation::synthesis
