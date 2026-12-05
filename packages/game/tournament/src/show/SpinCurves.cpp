#include "show/SpinCurves.hpp"

#include "show/ShowMath.hpp"

namespace dwe::game::tournament::show {

namespace {

// std_hud.c: STD_WIN_X_CURVE.
constexpr std::array<std::int32_t, 18> WinXCurve{0,    1,    5,    0xb,   0x14,  0x1f,
                                                 0x2d, 0x3d, 0x50, 0x65,  0x7d,  0x97,
                                                 0xb4, 0xd3, 0xf5, 0x119, 0x140, 0};

SpinCurves curves() {
  SpinCurves curves;
  for (std::int32_t i = 0x14; i < 0x29; ++i) {
    const auto k = static_cast<std::size_t>(i - 0x14);
    curves.rotationX.at(k) = ((i * 0x2000) / 40) & AngleMask;
    curves.rotationY.at(k) = (((i * 0x800) / 40) + 0x800) & AngleMask;
    curves.slide.at(k) = i < 0x25 ? WinXCurve.at(static_cast<std::size_t>(0x24 - i))
                                  : WinXCurve.at(static_cast<std::size_t>(i - 0x24));
  }
  return curves;
}

} // namespace

const SpinCurves& spinCurves() {
  static const SpinCurves table = curves();
  return table;
}

} // namespace dwe::game::tournament::show
