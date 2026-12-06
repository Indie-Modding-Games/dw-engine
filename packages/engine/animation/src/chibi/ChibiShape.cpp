#include "chibi/ChibiShape.hpp"

#include <algorithm>
#include <optional>
#include <vector>

#include "chibi/ChibiParts.hpp"

namespace dwe::animation::chibi {

using assets::ModelData;

namespace {

// Two joints closer than this (model units) are at the same place.
constexpr float SamePlace = 1.0F;

float factorOf(const ChibiProportions& proportions, BodyPart part) {
  switch (part) {
  case BodyPart::Neck:
    return proportions.neck;
  case BodyPart::Arm:
    return proportions.arm;
  case BodyPart::Leg:
    return proportions.leg;
  case BodyPart::Tail:
    return proportions.tail;
  case BodyPart::Wing:
    return proportions.wing;
  default:
    return 1.0F;
  }
}

// Scales by `along` in the direction `axis` (unit) and by `across` in the others.
glm::mat3 axisScale(glm::vec3 axis, float along, float across) {
  const glm::mat3 projection = glm::outerProduct(axis, axis);
  return (across * (glm::mat3{1.0F} - projection)) + (along * projection);
}

// A model-space direction in a joint's own space (the bind pose's).
glm::vec3 inJointSpace(const assets::ModelSkin& skin, std::uint32_t joint, glm::vec3 direction) {
  const glm::vec3 local = glm::mat3{skin.inverseBindMatrices[joint]} * direction;
  const float length = glm::length(local);
  return length > 0.0F ? local / length : glm::vec3{0.0F};
}

// Whether a bone of part `child` under one of part `parent` goes on with the same limb (a neck goes
// on with its head).
bool continues(BodyPart parent, BodyPart child) {
  return parent == child || (parent == BodyPart::Neck && child == BodyPart::Head);
}

// Where a limb segment points: to the first joint under it, down its longest branch, that is not
// at its own place; or to its own mesh's centre.
std::optional<glm::vec3> segmentDirection(const Skeleton& skeleton, std::uint32_t joint,
                                          BodyPart part, const std::vector<BodyPart>& parts) {
  const Bone& bone = skeleton.bones[joint];
  std::optional<std::uint32_t> at = joint;
  while (at) {
    std::optional<std::uint32_t> next;
    for (const std::uint32_t child : skeleton.bones[*at].children) {
      if (continues(part, parts[child]) &&
          (!next || skeleton.bones[child].treeVerts > skeleton.bones[*next].treeVerts)) {
        next = child;
      }
    }
    if (next && glm::length(skeleton.bones[*next].joint - bone.joint) > SamePlace) {
      return glm::normalize(skeleton.bones[*next].joint - bone.joint);
    }
    at = next;
  }
  if (bone.verts > 0) {
    const glm::vec3 centre = bone.sum / static_cast<float>(bone.verts);
    if (glm::length(centre - bone.joint) > SamePlace) {
      return glm::normalize(centre - bone.joint);
    }
  }
  return std::nullopt;
}

bool hasChildIn(const Skeleton& skeleton, std::uint32_t joint, BodyPart part,
                const std::vector<BodyPart>& parts) {
  return std::ranges::any_of(skeleton.bones[joint].children, [&](std::uint32_t child) {
    return continues(part, parts[child]) && skeleton.bones[child].treeVerts > 0;
  });
}

// The torso's axis: up for an upright body, forward for one on four legs; a serpent's body is its
// tail.
std::optional<glm::vec3> torsoAxisOf(BodyShape shape) {
  if (shape == BodyShape::Quadruped) {
    return glm::vec3{0.0F, 0.0F, 1.0F};
  }
  if (shape != BodyShape::Serpent) {
    return glm::vec3{0.0F, 1.0F, 0.0F};
  }
  return std::nullopt;
}

// The node of a joint: closer to the trunk along its axis when it hangs from it, or one segment
// of a limb, neck or tail after a shorter one; the head's scales everything under it.
void shapeNode(const ModelData& model, const Detected& found, const ChibiRig& rig,
               std::uint32_t joint, ChibiRig::Node& node) {
  const assets::ModelSkin& skin = *model.skin;
  const Bone& bone = found.skeleton.bones[joint];
  const std::vector<BodyPart>& parts = rig.classification.parts;
  const ChibiProportions& p = rig.proportions;
  const std::optional<glm::vec3> torsoAxis = torsoAxisOf(rig.classification.shape);
  if (bone.parent && found.trunk[*bone.parent] && torsoAxis) {
    node.translation = axisScale(inJointSpace(skin, *bone.parent, *torsoAxis), p.torso, 1.0F);
  } else if (bone.parent && found.skeleton.bones[*bone.parent].verts > 0 &&
             continues(parts[*bone.parent], parts[joint]) &&
             parts[*bone.parent] != BodyPart::Head) {
    node.translation = glm::mat3{factorOf(p, parts[*bone.parent])};
  }
  if (rig.classification.head == joint) {
    node.scale = p.head;
  }
}

// What a joint's own mesh is stretched by: the trunk along its axis, a limb along its segment and
// across by the girth, the end of an arm or leg by the size of a hand or foot.
std::optional<glm::mat4> shapeMesh(const ModelData& model, const Detected& found,
                                   const ChibiRig& rig, std::uint32_t joint) {
  const assets::ModelSkin& skin = *model.skin;
  const std::vector<BodyPart>& parts = rig.classification.parts;
  const ChibiProportions& p = rig.proportions;
  const BodyPart part = parts[joint];
  if (part == BodyPart::Trunk) {
    const auto torsoAxis = torsoAxisOf(rig.classification.shape);
    if (!torsoAxis) {
      return std::nullopt;
    }
    return glm::mat4{axisScale(inJointSpace(skin, joint, *torsoAxis), p.torso, 1.0F)};
  }
  if (!isLimbPart(part)) {
    return std::nullopt;
  }
  const bool extremity = !hasChildIn(found.skeleton, joint, part, parts);
  if (extremity && isArmOrLeg(part)) {
    return glm::mat4{glm::mat3{part == BodyPart::Arm ? p.hand : p.foot}};
  }
  if (const auto direction = segmentDirection(found.skeleton, joint, part, parts)) {
    return glm::mat4{axisScale(inJointSpace(skin, joint, *direction), factorOf(p, part), p.girth)};
  }
  return std::nullopt;
}

} // namespace

void shapeRig(const ModelData& model, const Detected& found, ChibiRig& rig) {
  const assets::ModelSkin& skin = *model.skin;
  rig.nodes.assign(model.nodes.size(), {});
  rig.mesh.assign(skin.joints.size(), glm::mat4{1.0F});
  for (const std::uint32_t joint : found.skeleton.order) {
    shapeNode(model, found, rig, joint, rig.nodes[skin.joints[joint]]);
    if (found.skeleton.bones[joint].verts == 0) {
      continue;
    }
    if (const auto mesh = shapeMesh(model, found, rig, joint)) {
      rig.mesh[joint] = *mesh;
    }
  }
}

} // namespace dwe::animation::chibi
