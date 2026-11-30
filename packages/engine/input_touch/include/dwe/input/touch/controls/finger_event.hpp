#pragma once

#include <dwe/core/math.hpp>
#include <dwe/input/touch/controls/finger_phase.hpp>

#include <cstdint>

namespace dwe::input::touch {

struct FingerEvent {
  FingerPhase phase;
  std::uint64_t id;
  // In parts of the window, 0..1.
  glm::vec2 at;
};

} // namespace dwe::input::touch
