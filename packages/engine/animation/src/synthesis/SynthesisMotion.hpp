#pragma once

#include <AssetsPartnerClips.hpp>
#include <ModelData.hpp>

namespace dwe::animation::synthesis {

// How a motion moves the body at one moment of its clip.
struct MotionPose {
  glm::vec3 bodyOffset{0.0F}; // model space
  glm::quat bodyTurn{1.0F, 0.0F, 0.0F, 0.0F};
  float headPitch = 0.0F;
  // Forward swing of each limb, degrees; arms' raise to the side, degrees.
  float leftArm = 0.0F;
  float rightArm = 0.0F;
  float leftLeg = 0.0F;
  float rightLeg = 0.0F;
  float armsRaise = 0.0F;
};

// The pose a motion adds at `u` (0 at the clip's start, 1 at its end); `hipsHeight` is the hips'.
[[nodiscard]] MotionPose motionAt(const assets::MotionRecipe& motion, float u, float hipsHeight,
                                  bool upright);

} // namespace dwe::animation::synthesis
