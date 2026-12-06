#pragma once

#include <FieldRules.hpp>

#include <cmath>
#include <cstdint>

namespace dwe::game::field {

// The frame of a fade `seconds` into it, from 1.
[[nodiscard]] inline std::int32_t fadeFrame(const TransitionRules& rules, float seconds) {
  // A little slack, so that ticks adding up to a frame's length land on that frame despite
  // rounding.
  constexpr float Slack = 1e-3F;
  return 1 + static_cast<std::int32_t>(std::floor((seconds / rules.frameSeconds) + Slack));
}

} // namespace dwe::game::field
