#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace dwe::game::tournament::show {

using SpinCurve = std::array<std::int32_t, 21>;

// std_hud.c: STD_loadWinLoseModel; vs_hud.c: VS_loadStageModels: the letters that fly in spinning,
// step by step (20 steps): their turns and the curve their outer two letters slide along
// (STD_WIN_X_CURVE).
struct SpinCurves {
  SpinCurve rotationX{};
  SpinCurve rotationY{};
  SpinCurve slide{};
};

[[nodiscard]] const SpinCurves& spinCurves();

} // namespace dwe::game::tournament::show
