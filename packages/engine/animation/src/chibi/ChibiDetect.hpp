#pragma once

#include <AnimationChibi.hpp>
#include <ModelData.hpp>

#include <cstdint>
#include <vector>

#include "chibi/ChibiSkeleton.hpp"

namespace dwe::animation::chibi {

// A leg's lowest vertex is within this share of the height of the model's lowest; a model whose
// lowest is above this share of its height flies.
inline constexpr float GroundShare = 0.0625F;

// A branch that hangs from the trunk, and what the detection took it for.
struct Branch {
  std::uint32_t root = 0;
  BodyPart part = BodyPart::None;
};

struct Detected {
  ChibiClassification classification;
  Skeleton skeleton;
  std::vector<bool> trunk;
  std::vector<Branch> branches;
};

// Finds the parts of a skinned model (see classifyChibi), keeping what it measured on the way.
[[nodiscard]] Detected detect(const assets::ModelData& model, const ChibiOverride* override);

} // namespace dwe::animation::chibi
