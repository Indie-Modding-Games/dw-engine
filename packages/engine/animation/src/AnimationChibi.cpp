#include <AnimationChibi.hpp>

#include "chibi/ChibiDetect.hpp"
#include "chibi/ChibiFit.hpp"
#include "chibi/ChibiMeasure.hpp"
#include "chibi/ChibiSkeleton.hpp"

namespace dwe::animation {

using assets::ModelData;

ChibiClassification classifyChibi(const ModelData& model, const ChibiOverride* override) {
  if (!model.skin || model.skin->joints.empty()) {
    return {};
  }
  return chibi::detect(model, override).classification;
}

BodyMeasure measureBody(const ModelData& model, const ChibiClassification& parts,
                        std::span<const glm::mat4> joints) {
  if (!model.skin || model.skin->joints.empty()) {
    return {};
  }
  return chibi::measure(model, chibi::readSkeleton(model), parts, joints);
}

std::vector<glm::mat4> restJoints(const ModelData& model) {
  return chibi::restMatrices(model);
}

ChibiRig buildChibiRig(const ModelData& model, const ChibiProfile& profile,
                       const ChibiOverride* override) {
  ChibiRig rig;
  rig.nodes.resize(model.nodes.size());
  // Fewer than a body root and two bones under it: nothing to reshape.
  constexpr std::size_t FewestJoints = 3;
  if (!model.skin || model.skin->joints.size() < FewestJoints ||
      (override != nullptr && override->off)) {
    return rig;
  }
  const chibi::Detected found = chibi::detect(model, override);
  if (found.skeleton.totalVerts == 0) {
    return rig;
  }
  rig.classification = found.classification;
  // A body the detection does not understand is left as it is (an override can give its shape).
  if (rig.classification.shape == BodyShape::Unknown) {
    return rig;
  }
  chibi::fitChibiRig(model, found, override, profile, rig);
  return rig;
}

} // namespace dwe::animation
