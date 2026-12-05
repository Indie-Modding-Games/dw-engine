#include "synthesis/SynthesisRetarget.hpp"

#include <AnimationClipSampling.hpp>

#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "synthesis/SynthesisClip.hpp"
#include "synthesis/SynthesisMath.hpp"

namespace dwe::animation::synthesis {

using assets::AnimationClip;
using assets::ModelData;
using assets::NodeTransform;
using assets::PartnerClipRecipe;

namespace {

glm::vec3 scaledLike(glm::vec3 targetRest, glm::vec3 donorRest, glm::vec3 donorPosed) {
  glm::vec3 out{};
  for (glm::length_t axis = 0; axis < 3; ++axis) {
    out[axis] = std::abs(donorRest[axis]) > ScaleEpsilon
                    ? targetRest[axis] * donorPosed[axis] / donorRest[axis]
                    : donorPosed[axis];
  }
  return out;
}

// The donor at one moment of its clip.
struct DonorFrame {
  std::vector<NodeTransform> pose;
  std::vector<glm::quat> global;
};

class Retargeter {
public:
  Retargeter(const Skeleton& target, const Skeleton& donor, const PartnerClipRecipe& recipe)
      : target_{target}, donor_{donor}, recipe_{recipe}, follows_(target.model->nodes.size()),
        scale_{hipsScale(target, donor)} {
    for (std::uint32_t joint = 0; joint < target.joints(); ++joint) {
      if (const std::optional<std::uint32_t> donorJoint = recipe.donorJoint(joint)) {
        follows_[target.nodeOf(joint)] = donor.nodeOf(*donorJoint);
      }
    }
  }

  // The target's pose when the donor is posed so.
  [[nodiscard]] std::vector<NodeTransform> poseFor(const DonorFrame& donor) const {
    const ModelData& model = *target_.model;
    std::vector<NodeTransform> pose = target_.rest;
    walkRotations(model, [&](std::uint32_t node, const glm::quat& parentGlobal) {
      if (const std::optional<std::uint32_t> from = follows_[node];
          from && (!target_.root || node != *target_.root)) {
        follow(node, *from, parentGlobal, donor, pose[node]);
      }
      return pose[node].rotation;
    });
    return pose;
  }

private:
  // The hips' bob is scaled by the ratio of the hips' heights.
  static float hipsScale(const Skeleton& target, const Skeleton& donor) {
    return donor.hipsHeight > 0.0F && target.hipsHeight > 0.0F
               ? target.hipsHeight / donor.hipsHeight
               : 1.0F;
  }

  // A node takes the turn of the donor node it follows, from its rest pose in model space.
  void follow(std::uint32_t node, std::uint32_t from, const glm::quat& parentGlobal,
              const DonorFrame& donor, NodeTransform& out) const {
    const glm::quat turn = donor.global[from] * glm::inverse(donor_.restGlobal[from]);
    out.rotation = glm::normalize(glm::inverse(parentGlobal) * turn * target_.restGlobal[node]);
    // The donor's own bone moves (the hips' bob, a same skeleton's sliding joints), scaled.
    const bool hips = target_.hips && donor_.hips && node == *target_.hips && from == *donor_.hips;
    if (recipe_.sameBones || hips) {
      out.translation = target_.rest[node].translation +
                        ((donor.pose[from].translation - donor_.rest[from].translation) * scale_);
    }
    if (recipe_.sameBones) {
      out.scale =
          scaledLike(target_.rest[node].scale, donor_.rest[from].scale, donor.pose[from].scale);
    }
  }

  const Skeleton& target_;
  const Skeleton& donor_;
  const PartnerClipRecipe& recipe_;
  // The donor node each node follows.
  std::vector<std::optional<std::uint32_t>> follows_;
  float scale_;
};

} // namespace

AnimationClip retarget(const Skeleton& target, const Skeleton& donor,
                       const PartnerClipRecipe& recipe, const AnimationClip& donorClip) {
  AnimationClip clip = shellOf(target, donorClip, recipe.donor, "moved from");
  const Retargeter retargeter{target, donor, recipe};
  Frames frames{.times = timesOf(donorClip), .poses = {}};
  DonorFrame at{.pose = std::vector<NodeTransform>(donor.rest.size()), .global = {}};
  for (const float time : frames.times) {
    sampleClip(*donor.model, donorClip, time, at.pose);
    at.global = globalRotations(*donor.model, at.pose);
    frames.poses.push_back(retargeter.poseFor(at));
  }
  writeChannels(target, frames, clip);
  return clip;
}

} // namespace dwe::animation::synthesis
