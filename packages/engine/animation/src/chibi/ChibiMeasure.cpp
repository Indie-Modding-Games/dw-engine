#include "chibi/ChibiMeasure.hpp"

#include <AnimationClipSampling.hpp>

#include <algorithm>
#include <array>
#include <cmath>

#include "chibi/ChibiParts.hpp"

namespace dwe::animation::chibi {

using assets::ModelData;

namespace {

// A hand's or foot's size counts the vertices of the arm or leg past this share of its reach.
constexpr float EndShare = 0.7F;

glm::vec3 skinned(std::span<const glm::mat4> joints, std::uint32_t joint, glm::vec3 at) {
  return glm::vec3{joints[joint] * glm::vec4{at, 1.0F}};
}

struct Box {
  glm::vec3 low{Infinity};
  glm::vec3 high{-Infinity};

  void add(glm::vec3 at) {
    low = glm::min(low, at);
    high = glm::max(high, at);
  }
  [[nodiscard]] bool empty() const { return low.x > high.x; }
  [[nodiscard]] glm::vec3 size() const { return empty() ? glm::vec3{0.0F} : high - low; }
  [[nodiscard]] float largest() const {
    const glm::vec3 side = size();
    return std::max({side.x, side.y, side.z});
  }
};

std::optional<BodyRatio> reachRatio(BodyPart part) {
  switch (part) {
  case BodyPart::Arm:
    return BodyRatio::Arm;
  case BodyPart::Leg:
    return BodyRatio::Leg;
  case BodyPart::Neck:
    return BodyRatio::Neck;
  case BodyPart::Tail:
    return BodyRatio::Tail;
  case BodyPart::Wing:
    return BodyRatio::Wing;
  default:
    return std::nullopt;
  }
}

// What the mesh says of each limb, per bone and filled at the limb's first bone.
struct Limbs {
  // Each bone's limb: the first bone of the part it belongs to.
  std::vector<std::uint32_t> root;
  std::vector<glm::vec3> rootAt;
  // How far the farthest vertex is from the limb's root, and where.
  std::vector<float> reach;
  std::vector<glm::vec3> farthest;
  // The extent of the limb's end across it.
  std::vector<glm::vec2> endLow;
  std::vector<glm::vec2> endHigh;
};

// The boxes of the whole model and of its parts.
struct Boxes {
  Box all;
  Box trunk;
  Box body;
  Box head;
};

class BodyMeasurer {
public:
  BodyMeasurer(const ModelData& model, const Skeleton& skeleton, const ChibiClassification& shape,
               std::span<const glm::mat4> joints)
      : model_{model}, skeleton_{skeleton}, shape_{shape}, joints_{joints},
        count_{skeleton.bones.size()} {}

  [[nodiscard]] BodyMeasure run() {
    if (shape_.parts.size() != count_ || joints_.size() < count_) {
      return {};
    }
    findLimbs();
    scanBody();
    scanLimbEnds();
    if (boxes_.trunk.empty() && shape_.shape == BodyShape::Serpent) {
      boxes_.trunk = boxes_.body;
    }
    if (boxes_.all.empty() || boxes_.trunk.empty()) {
      return {};
    }
    setBodyRatios();
    setLimbRatios();
    return out_;
  }

private:
  void set(BodyRatio ratio, float value) { out_.ratios[static_cast<std::size_t>(ratio)] = value; }

  // Each limb's first bone, for every bone of it, and where each limb's first bone is.
  void findLimbs() {
    limbs_.root.resize(count_);
    for (const std::uint32_t joint : skeleton_.order) {
      const auto& parent = skeleton_.bones[joint].parent;
      limbs_.root[joint] =
          parent && shape_.parts[*parent] == shape_.parts[joint] ? limbs_.root[*parent] : joint;
    }
    limbs_.rootAt.resize(count_);
    for (std::uint32_t joint = 0; joint < count_; ++joint) {
      limbs_.rootAt[joint] = skinned(joints_, joint, skeleton_.bones[joint].joint);
    }
    limbs_.reach.assign(count_, 0.0F);
    limbs_.farthest.resize(count_);
    limbs_.endLow.assign(count_, glm::vec2{Infinity});
    limbs_.endHigh.assign(count_, glm::vec2{-Infinity});
  }

  void addToLimb(std::uint32_t joint, glm::vec3 at) {
    const std::uint32_t root = limbs_.root[joint];
    const float far = glm::length(at - limbs_.rootAt[root]);
    if (far > limbs_.reach[root]) {
      limbs_.reach[root] = far;
      limbs_.farthest[root] = at;
    }
  }

  void addVertex(std::uint32_t joint, glm::vec3 at) {
    boxes_.all.add(at);
    const BodyPart part = shape_.parts[joint];
    if (part == BodyPart::Trunk) {
      boxes_.trunk.add(at);
    } else if (part == BodyPart::Head) {
      boxes_.head.add(at);
    } else if (isLimbPart(part)) {
      if (part == BodyPart::Tail) {
        // A serpent's body is its tail (its trunk often has no mesh of its own).
        boxes_.body.add(at);
      }
      addToLimb(joint, at);
    }
  }

  // The boxes of the parts and how far each limb reaches.
  void scanBody() {
    for (const assets::ModelPrimitive& primitive : model_.primitives) {
      for (const assets::ModelVertex& vertex : primitive.vertices) {
        const std::uint16_t joint = vertex.joints[0];
        if (joint < count_) {
          addVertex(joint, skinned(joints_, joint, vertex.position));
        }
      }
    }
  }

  // The axes across each limb, from its root to its farthest vertex.
  [[nodiscard]] std::vector<glm::mat3> acrossLimbs() const {
    std::vector<glm::mat3> across(count_, glm::mat3{1.0F});
    for (std::uint32_t joint = 0; joint < count_; ++joint) {
      if (limbs_.reach[joint] > 0.0F) {
        const glm::vec3 along = glm::normalize(limbs_.farthest[joint] - limbs_.rootAt[joint]);
        const glm::vec3 side = std::abs(along.y) < 0.9F ? glm::vec3{0, 1, 0} : glm::vec3{1, 0, 0};
        const glm::vec3 u = glm::normalize(glm::cross(along, side));
        across[joint] = glm::transpose(glm::mat3{u, glm::cross(along, u), along});
      }
    }
    return across;
  }

  // A hand's or foot's size: how big the end of the arm or leg is (its vertices past EndShare of
  // its reach) across the limb, whatever bones it is made of.
  void scanLimbEnds() {
    const std::vector<glm::mat3> across = acrossLimbs();
    for (const assets::ModelPrimitive& primitive : model_.primitives) {
      for (const assets::ModelVertex& vertex : primitive.vertices) {
        const std::uint16_t joint = vertex.joints[0];
        if (joint < count_ && isArmOrLeg(shape_.parts[joint])) {
          addToEnd(across, joint, skinned(joints_, joint, vertex.position));
        }
      }
    }
  }

  void addToEnd(const std::vector<glm::mat3>& across, std::uint32_t joint, glm::vec3 at) {
    const std::uint32_t root = limbs_.root[joint];
    const glm::vec3 fromRoot = at - limbs_.rootAt[root];
    if (glm::length(fromRoot) >= EndShare * limbs_.reach[root]) {
      const glm::vec2 flat{across[root] * fromRoot};
      limbs_.endLow[root] = glm::min(limbs_.endLow[root], flat);
      limbs_.endHigh[root] = glm::max(limbs_.endHigh[root], flat);
    }
  }

  // The height, the torso, and the ratios of the head and the torso.
  void setBodyRatios() {
    const Boxes& b = boxes_;
    out_.height = std::max(b.all.size().y, 1.0F);
    out_.length = std::max(b.all.size().z, 1.0F);
    const glm::vec3 trunkSize = b.trunk.size();
    out_.torso = std::max(shape_.shape == BodyShape::Quadruped ? trunkSize.z
                          : shape_.shape == BodyShape::Serpent ? b.trunk.largest()
                                                               : trunkSize.y,
                          1.0F);
    if (!b.head.empty()) {
      set(BodyRatio::Head, b.head.largest() / out_.height);
      set(BodyRatio::HeadSize, b.head.largest() / out_.torso);
      set(BodyRatio::HeadWidth, b.head.size().x / std::max(trunkSize.x, 1.0F));
    }
    if (shape_.shape != BodyShape::Serpent) {
      set(BodyRatio::Torso, out_.torso / out_.height);
    }
  }

  // The mean over the limbs (or hands, feet) of each kind.
  void setLimbRatios() {
    std::array<float, BodyRatioCount> sum{};
    std::array<int, BodyRatioCount> seen{};
    const auto add = [&](BodyRatio ratio, float value) {
      sum[static_cast<std::size_t>(ratio)] += value;
      ++seen[static_cast<std::size_t>(ratio)];
    };
    for (std::uint32_t joint = 0; joint < count_; ++joint) {
      const BodyPart part = shape_.parts[joint];
      if (!isLimbPart(part) || limbs_.root[joint] != joint || limbs_.reach[joint] <= 0.0F) {
        continue;
      }
      add(*reachRatio(part), limbs_.reach[joint]);
      if (isArmOrLeg(part) && limbs_.endLow[joint].x <= limbs_.endHigh[joint].x) {
        const glm::vec2 size = limbs_.endHigh[joint] - limbs_.endLow[joint];
        add(part == BodyPart::Arm ? BodyRatio::Hand : BodyRatio::Foot, std::max(size.x, size.y));
      }
    }
    for (const BodyRatio ratio : BodyRatios) {
      const auto index = static_cast<std::size_t>(ratio);
      if (seen[index] > 0) {
        set(ratio, sum[index] / static_cast<float>(seen[index]) / out_.torso);
      }
    }
  }

  const ModelData& model_;
  const Skeleton& skeleton_;
  const ChibiClassification& shape_;
  std::span<const glm::mat4> joints_;
  std::size_t count_;
  Limbs limbs_;
  Boxes boxes_;
  BodyMeasure out_;
};

} // namespace

BodyMeasure measure(const ModelData& model, const Skeleton& skeleton,
                    const ChibiClassification& shape, std::span<const glm::mat4> joints) {
  return BodyMeasurer{model, skeleton, shape, joints}.run();
}

std::vector<glm::mat4> restMatrices(const ModelData& model) {
  std::vector<assets::NodeTransform> rest(model.nodes.size());
  restPose(model, rest);
  std::vector<glm::mat4> world(model.nodes.size());
  std::vector<glm::mat4> joints(jointCount(model));
  computeJointMatrices(model, rest, world, joints);
  return joints;
}

std::pair<float, std::uint16_t> lowestVertex(const ModelData& model,
                                             std::span<const glm::mat4> joints) {
  std::pair<float, std::uint16_t> lowest{Infinity, 0};
  for (const assets::ModelPrimitive& primitive : model.primitives) {
    for (const assets::ModelVertex& vertex : primitive.vertices) {
      const std::uint16_t joint = vertex.joints[0];
      if (joint >= joints.size()) {
        continue;
      }
      const float y = (joints[joint] * glm::vec4{vertex.position, 1.0F}).y;
      if (y < lowest.first) {
        lowest = {y, joint};
      }
    }
  }
  return lowest;
}

} // namespace dwe::animation::chibi
