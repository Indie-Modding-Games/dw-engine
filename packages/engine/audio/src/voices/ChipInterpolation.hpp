#pragma once

#include <array>
#include <cmath>
#include <cstddef>

namespace dwe::audio {

// The weights of the four samples around a point between the second and the third: the bell curve
// of the original's sound chip (docs/architecture/audio.md, "Song levels").
using ChipWeights = std::array<float, 4>;

inline constexpr std::size_t ChipInterpolationSteps = 256;

inline ChipWeights chipWeights(float fraction) {
  constexpr float Spread = 0.3197F;
  ChipWeights weights{};
  float sum = 0.0F;
  for (std::size_t i = 0; i < weights.size(); ++i) {
    const float distance = static_cast<float>(i) - 1.0F - fraction;
    weights[i] = std::exp(-distance * distance / (2.0F * Spread));
    sum += weights[i];
  }
  for (float& weight : weights) {
    weight /= sum;
  }
  return weights;
}

inline float chipInterpolate(float before, float from, float to, float after, float fraction) {
  static const auto Table = [] {
    std::array<ChipWeights, ChipInterpolationSteps + 1> table{};
    for (std::size_t step = 0; step < table.size(); ++step) {
      table[step] = chipWeights(static_cast<float>(step) / ChipInterpolationSteps);
    }
    return table;
  }();
  const ChipWeights& weight =
      Table[static_cast<std::size_t>((fraction * ChipInterpolationSteps) + 0.5F)];
  return (before * weight[0]) + (from * weight[1]) + (to * weight[2]) + (after * weight[3]);
}

} // namespace dwe::audio
