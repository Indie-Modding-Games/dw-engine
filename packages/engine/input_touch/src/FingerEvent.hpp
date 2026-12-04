#pragma once

#include <CoreMath.hpp>

#include <cstdint>

#include "controls/FingerPhase.hpp"

namespace dwe::input::touch {

struct FingerEvent {
  FingerPhase phase;
  std::uint64_t id;
  // In parts of the window, 0..1.
  glm::vec2 at;
};

} // namespace dwe::input::touch
