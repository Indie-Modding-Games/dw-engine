#pragma once

#include <CoreMath.hpp>
#include <ModelData.hpp>

#include <span>
#include <vector>

namespace dwe::animation {

// The pose of a model instance and the skinning matrices drawn from it.
class SkinPose {
public:
  // Starts at the model's rest pose.
  explicit SkinPose(const assets::ModelData& model);

  [[nodiscard]] std::span<assets::NodeTransform> nodes() { return pose_; }
  [[nodiscard]] std::span<const assets::NodeTransform> nodes() const { return pose_; }
  [[nodiscard]] std::span<const glm::mat4> joints() const { return joints_; }
  // Computes the joint matrices of the pose as it is now.
  void updateJoints(const assets::ModelData& model);

private:
  std::vector<assets::NodeTransform> pose_;
  std::vector<glm::mat4> nodeWorld_;
  std::vector<glm::mat4> joints_;
};

} // namespace dwe::animation
