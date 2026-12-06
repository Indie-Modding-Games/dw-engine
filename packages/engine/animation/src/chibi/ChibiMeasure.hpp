#pragma once

#include <AnimationChibi.hpp>
#include <ModelData.hpp>

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "chibi/ChibiSkeleton.hpp"

namespace dwe::animation::chibi {

// The proportions of a model whose parts were found, posed with these skinning matrices.
[[nodiscard]] BodyMeasure measure(const assets::ModelData& model, const Skeleton& skeleton,
                                  const ChibiClassification& shape,
                                  std::span<const glm::mat4> joints);

// The rest pose's skinning matrices of a model.
[[nodiscard]] std::vector<glm::mat4> restMatrices(const assets::ModelData& model);

// The lowest skinned vertex's height and its joint.
[[nodiscard]] std::pair<float, std::uint16_t> lowestVertex(const assets::ModelData& model,
                                                           std::span<const glm::mat4> joints);

} // namespace dwe::animation::chibi
