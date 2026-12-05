#pragma once

#include <array>
#include <cstdint>

namespace dwe::game::battle {

// A vector of the effect scripts (battle_effect.c: EfeVector, EfeColor), in the console's axes
// (y down) and units.
struct EffectVector {
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t z = 0;

  bool operator==(const EffectVector&) const = default;
};

// A transform of the console (MATRIX): a rotation and scale where 4096 is 1, and a translation.
struct EffectMatrix {
  std::array<std::array<std::int32_t, 3>, 3> m{{{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}};
  EffectVector t;

  bool operator==(const EffectMatrix&) const = default;
};

// A point on the screen, in the original's pixels from the screen's centre (x right, y down).
struct EffectScreenPoint {
  std::int32_t x = 0;
  std::int32_t y = 0;

  bool operator==(const EffectScreenPoint&) const = default;
};

// The original's 320 x 240 screen (main.c: GsInitGraph), around its centre.
inline constexpr EffectScreenPoint OriginalScreen{.x = 320, .y = 240};

} // namespace dwe::game::battle
