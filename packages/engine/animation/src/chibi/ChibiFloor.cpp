#include "chibi/ChibiFloor.hpp"

#include <algorithm>
#include <tuple>
#include <vector>

#include "chibi/ChibiMeasure.hpp"
#include "chibi/ChibiShape.hpp"

namespace dwe::animation::chibi {

using assets::ModelData;

namespace {

// With the feet on the floor, how many times a part that goes through it is shortened, and how far
// below the original's lowest point it may reach.
constexpr int Rounds = 8;
constexpr float Slack = 1.0F;

// Shrinks a part a little, so that it reaches less far; false if that part cannot shrink.
bool shrinkPart(ChibiProportions& p, BodyPart part) {
  constexpr float Step = 0.9F;
  switch (part) {
  case BodyPart::Arm:
    p.arm = std::max(ChibiMinFactor, p.arm * Step);
    return p.arm > ChibiMinFactor;
  case BodyPart::Tail:
    p.tail *= Step;
    return true;
  case BodyPart::Wing:
    p.wing *= Step;
    return true;
  case BodyPart::Neck:
    p.neck *= Step;
    return true;
  case BodyPart::Head:
    p.head = std::max(1.0F, p.head * Step);
    return p.head > 1.0F;
  default:
    return false;
  }
}

BodyMeasure measureDrawn(const ModelData& model, const Detected& found, const ChibiRig& rig,
                         std::span<const glm::mat4> joints) {
  return measure(model, found.skeleton, rig.classification, joints);
}

// A model that flies: its lowest point in the rest pose stays where the original's is.
void liftFlyer(const ModelData& model, const Detected& found, ChibiRig& rig, RestPose& pose,
               float originalLowest) {
  rig.lift = 0.0F;
  const std::vector<glm::mat4>& drawn = pose.draw(rig);
  rig.lift = originalLowest - lowestVertex(model, drawn).first;
  rig.drawn = measureDrawn(model, found, rig, drawn);
}

// The legs' vertices (the whole body's for a model without legs), once for each place.
void collectGround(const ModelData& model, ChibiRig& rig) {
  const ChibiClassification& shape = rig.classification;
  for (const assets::ModelPrimitive& primitive : model.primitives) {
    for (const assets::ModelVertex& vertex : primitive.vertices) {
      const std::uint16_t joint = vertex.joints[0];
      if (joint < shape.parts.size() && (shape.legs == 0 || shape.parts[joint] == BodyPart::Leg)) {
        rig.ground.push_back({.joint = joint, .position = vertex.position});
      }
    }
  }
  // The mesh repeats a corner for each face's texture coordinates; one is enough.
  const auto key = [](const ChibiRig::GroundPoint& point) {
    return std::tuple{point.joint, point.position.x, point.position.y, point.position.z};
  };
  std::ranges::sort(rig.ground, {}, key);
  const auto repeated = std::ranges::unique(rig.ground, {}, key);
  rig.ground.erase(repeated.begin(), repeated.end());
}

// With the feet on the floor, nothing else goes through it in the rest pose: a long arm (or a
// tail, a wing, a drooping head) that would is shortened a step at a time.
void shortenBelowFloor(const ModelData& model, const Detected& found, ChibiRig& rig, RestPose& pose,
                       float originalLowest) {
  for (int round = 0; round < Rounds; ++round) {
    const auto [lowest, joint] = lowestVertex(model, pose.draw(rig));
    if (lowest >= originalLowest - Slack ||
        !shrinkPart(rig.proportions, rig.classification.parts[joint])) {
      break;
    }
    shapeRig(model, found, rig);
  }
}

} // namespace

void settleOnFloor(const ModelData& model, const Detected& found, ChibiRig& rig, RestPose& pose) {
  const bool flies = found.skeleton.ground > GroundShare * found.skeleton.height;
  const float originalLowest = lowestVertex(model, pose.original()).first;
  if (flies) {
    liftFlyer(model, found, rig, pose, originalLowest);
    return;
  }
  collectGround(model, rig);
  shortenBelowFloor(model, found, rig, pose, originalLowest);
  rig.drawn = measureDrawn(model, found, rig, pose.draw(rig));
}

} // namespace dwe::animation::chibi
