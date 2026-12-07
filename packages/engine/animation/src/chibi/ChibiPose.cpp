#include <AnimationChibi.hpp>
#include <AnimationClipSampling.hpp>
#include <CoreAssert.hpp>

#include <algorithm>

#include "chibi/ChibiSkeleton.hpp"

namespace dwe::animation {

namespace {

using assets::ModelData;
using assets::NodeTransform;

// Each node's world matrix: the pose with the rig's change to its translation and its scale.
void poseNodes(const ModelData& model, const ChibiRig& rig, std::span<const NodeTransform> pose,
               std::span<glm::mat4> nodeWorld) {
  for (const std::uint32_t n : model.nodeOrder) {
    const ChibiRig::Node& node = rig.nodes[n];
    const NodeTransform& at = pose[n];
    const glm::vec3 translation = node.translation * at.translation;
    const glm::mat4 local = glm::translate(glm::mat4{1.0F}, translation) *
                            glm::mat4_cast(at.rotation) *
                            glm::scale(glm::mat4{1.0F}, at.scale * node.scale);
    const auto& parent = model.nodes[n].parent;
    nodeWorld[n] = parent ? nodeWorld[*parent] * local : local;
  }
}

void liftBy(std::span<glm::mat4> joints, float height) {
  const glm::mat4 lift = glm::translate(glm::mat4{1.0F}, glm::vec3{0.0F, height, 0.0F});
  for (glm::mat4& joint : joints) {
    joint = lift * joint;
  }
}

// Only the height of each point: the matrices' second row.
float heightOf(const glm::mat4& joint, const glm::vec3& at) {
  return (joint[0][1] * at.x) + (joint[1][1] * at.y) + (joint[2][1] * at.z) + joint[3][1];
}

// On every frame the lowest point of what stands on the ground is as high as the original's: the
// feet touch the floor (and leave it in a jump) as they do.
void keepFeetOnGround(const ChibiRig& rig, std::span<const glm::mat4> original,
                      std::span<glm::mat4> out) {
  constexpr float Infinity = chibi::Infinity;
  float lowest = Infinity;
  float lowestOriginal = Infinity;
  for (const ChibiRig::GroundPoint& point : rig.ground) {
    lowest = std::min(lowest, heightOf(out[point.joint], point.position));
    lowestOriginal = std::min(lowestOriginal, heightOf(original[point.joint], point.position));
  }
  if (lowest != Infinity) {
    liftBy(out, lowestOriginal - lowest);
  }
}

} // namespace

void computeChibiJointMatrices(const ModelData& model, const ChibiRig& rig,
                               std::span<const NodeTransform> pose,
                               std::span<const glm::mat4> original, std::span<glm::mat4> nodeWorld,
                               std::span<glm::mat4> out) {
  DWE_ASSERT(original.size() == out.size());
  if (!rig.active || !model.skin) {
    std::ranges::copy(original, out.begin());
    return;
  }
  DWE_ASSERT(pose.size() == model.nodes.size() && nodeWorld.size() == model.nodes.size() &&
             rig.nodes.size() == model.nodes.size() && out.size() == jointCount(model) &&
             rig.mesh.size() == out.size());
  poseNodes(model, rig, pose, nodeWorld);
  const glm::mat4 size = glm::scale(glm::mat4{1.0F}, glm::vec3{rig.size});
  for (std::size_t j = 0; j < out.size(); ++j) {
    out[j] =
        size * nodeWorld[model.skin->joints[j]] * rig.mesh[j] * model.skin->inverseBindMatrices[j];
  }
  if (rig.lift) {
    liftBy(out, *rig.lift);
    return;
  }
  keepFeetOnGround(rig, original, out);
}

float lowestPoint(const ModelData& model, std::span<const glm::mat4> joints) {
  float lowest = chibi::Infinity;
  for (const assets::ModelPrimitive& primitive : model.primitives) {
    for (const assets::ModelVertex& vertex : primitive.vertices) {
      const std::size_t joint = model.skin ? vertex.joints[0] : 0;
      if (joint < joints.size()) {
        lowest = std::min(lowest, (joints[joint] * glm::vec4{vertex.position, 1.0F}).y);
      }
    }
  }
  return lowest == chibi::Infinity ? 0.0F : lowest;
}

} // namespace dwe::animation
