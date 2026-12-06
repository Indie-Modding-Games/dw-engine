#include "player/SkinPose.hpp"

#include <AnimationClipSampling.hpp>

namespace dwe::animation {

SkinPose::SkinPose(const assets::ModelData& model)
    : pose_(model.nodes.size()), nodeWorld_(model.nodes.size()), joints_(jointCount(model)) {
  restPose(model, pose_);
  updateJoints(model);
}

void SkinPose::updateJoints(const assets::ModelData& model) {
  computeJointMatrices(model, pose_, nodeWorld_, joints_);
}

} // namespace dwe::animation
