#include "synthesis/SynthesisProcedural.hpp"

#include <AnimationClipSampling.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "synthesis/SynthesisClip.hpp"
#include "synthesis/SynthesisMath.hpp"
#include "synthesis/SynthesisMotion.hpp"

namespace dwe::animation::synthesis {

using assets::AnimationClip;
using assets::BoneGroups;
using assets::ModelData;
using assets::MotionRecipe;
using assets::NodeTransform;
using assets::PartnerClipRecipe;

namespace {

glm::vec3 spinAxis(assets::SpinAxis axis) {
  switch (axis) {
  case assets::SpinAxis::X:
    return AxisX;
  case assets::SpinAxis::Y:
    return AxisY;
  case assets::SpinAxis::Z:
    return AxisZ;
  }
  return AxisX;
}

// The base of a procedural clip: the model's own idle at a time, round its length.
void basePose(const Skeleton& target, const std::optional<AnimationClip>& idle, float time,
              std::vector<NodeTransform>& pose) {
  if (!idle || idle->duration <= 0.0F) {
    pose = target.rest;
    return;
  }
  sampleClip(*target.model, *idle, std::fmod(time, idle->duration), pose);
}

// The model-space turn each node takes on top of its parent's, this frame.
std::vector<glm::quat> turnsOf(const Skeleton& target, const BoneGroups& groups,
                               const MotionPose& at) {
  std::vector<glm::quat> turns(target.model->nodes.size(), NoTurn);
  const auto turnAll = [&](const std::vector<std::uint32_t>& joints, glm::quat turn) {
    for (const std::uint32_t joint : joints) {
      turns[target.nodeOf(joint)] = turn;
    }
  };
  // A forward swing takes a hanging limb's end towards +z: a turn the other way about x.
  turnAll(groups.leftArm, about(AxisZ, at.armsRaise) * about(AxisX, -at.leftArm));
  turnAll(groups.rightArm, about(AxisZ, -at.armsRaise) * about(AxisX, -at.rightArm));
  turnAll(groups.leftLeg, about(AxisX, -at.leftLeg));
  turnAll(groups.rightLeg, about(AxisX, -at.rightLeg));
  turnAll(groups.head, about(AxisX, at.headPitch));
  turns[target.nodeOf(groups.body)] = at.bodyTurn;
  return turns;
}

// Turns each node by its turn and moves the body, parents before children.
void applyTurns(const Skeleton& target, const BoneGroups& groups, const MotionPose& at,
                std::vector<NodeTransform>& pose) {
  const ModelData& model = *target.model;
  const std::vector<glm::quat> turns = turnsOf(target, groups, at);
  const std::uint32_t body = target.nodeOf(groups.body);
  walkRotations(model, [&](std::uint32_t node, const glm::quat& parentGlobal) {
    pose[node].rotation = glm::normalize(glm::inverse(parentGlobal) * turns[node] * parentGlobal *
                                         pose[node].rotation);
    if (node == body) {
      pose[node].translation += glm::inverse(parentGlobal) * at.bodyOffset;
    }
    return pose[node].rotation;
  });
}

void spinJoints(const Skeleton& target, const BoneGroups& groups, float time,
                std::vector<NodeTransform>& pose) {
  const float degrees = 360.0F * groups.spin->turnsPerSecond * time;
  for (const std::uint32_t joint : groups.spin->joints) {
    NodeTransform& spun = pose[target.nodeOf(joint)];
    spun.rotation = spun.rotation * about(spinAxis(groups.spin->axis), degrees);
  }
}

} // namespace

AnimationClip procedural(const Skeleton& target, const PartnerClipRecipe& recipe,
                         const BoneGroups& groups, const MotionRecipe& motion,
                         const AnimationClip& donorClip, const std::optional<AnimationClip>& idle) {
  AnimationClip clip = shellOf(target, donorClip, recipe.donor, "timed by");
  Frames frames{.times = timesOf(donorClip), .poses = {}};
  const float start = frames.times.front();
  const float length = frames.times.back() - start;
  std::vector<NodeTransform> pose(target.model->nodes.size());
  for (const float time : frames.times) {
    const float u = length > 0.0F ? (time - start) / length : 0.0F;
    basePose(target, idle, time, pose);
    applyTurns(target, groups, motionAt(motion, u, target.hipsHeight, groups.upright), pose);
    if (groups.spin) {
      spinJoints(target, groups, time, pose);
    }
    if (target.root) {
      pose[*target.root] = target.rest[*target.root];
    }
    frames.poses.push_back(pose);
  }
  writeChannels(target, frames, clip);
  return clip;
}

} // namespace dwe::animation::synthesis
