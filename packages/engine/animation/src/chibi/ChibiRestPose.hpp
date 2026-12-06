#pragma once

#include <AnimationChibi.hpp>
#include <ModelData.hpp>

#include <vector>

namespace dwe::animation::chibi {

// A model's rest pose, as it is and as a rig draws it, with the scratch the chibi matrices need.
class RestPose {
public:
  explicit RestPose(const assets::ModelData& model);

  // The rest pose's own skinning matrices.
  [[nodiscard]] const std::vector<glm::mat4>& original() const { return original_; }
  // The rest pose's skinning matrices as the rig draws them now.
  [[nodiscard]] const std::vector<glm::mat4>& draw(const ChibiRig& rig);

private:
  const assets::ModelData& model_;
  std::vector<assets::NodeTransform> rest_;
  std::vector<glm::mat4> original_;
  std::vector<glm::mat4> world_;
  std::vector<glm::mat4> drawn_;
};

} // namespace dwe::animation::chibi
