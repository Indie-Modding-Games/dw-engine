#include "chibi/ChibiRestPose.hpp"

#include <AnimationClipSampling.hpp>

#include "chibi/ChibiMeasure.hpp"

namespace dwe::animation::chibi {

RestPose::RestPose(const assets::ModelData& model)
    : model_{model}, rest_(model.nodes.size()), original_{restMatrices(model)},
      world_(model.nodes.size()), drawn_(original_.size()) {
  restPose(model, rest_);
}

const std::vector<glm::mat4>& RestPose::draw(const ChibiRig& rig) {
  computeChibiJointMatrices(model_, rig, rest_, original_, world_, drawn_);
  return drawn_;
}

} // namespace dwe::animation::chibi
