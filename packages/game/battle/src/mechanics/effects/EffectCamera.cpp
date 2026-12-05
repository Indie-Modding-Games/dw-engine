#include "mechanics/effects/EffectCamera.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "mechanics/effects/effect_math.hpp"

namespace dwe::game::battle {

namespace {

namespace fx = effect_math;

// BTL_setupFixedCamera: GsSetProjection(0x200) and a view from (0, 0, -0x7d0) at the origin, no
// turn: GsWSMATRIX is the identity moved 0x7d0 along z.
constexpr std::int32_t FixedProjection = 0x200;
constexpr std::int32_t FixedDistance = 0x7D0;
// The GTE's perspective (RTPS): IR saturates at 0x7fff, SZ at 0xffff, H / SZ at 0x1ffff (also when
// SZ is at most H / 2), the screen x and y at -0x400 and 0x3ff.
constexpr std::int64_t GteVectorLimit = 0x7FFF;
constexpr std::int64_t GteDepthLimit = 0xFFFF;
constexpr std::int64_t GteDivideLimit = 0x1FFFF;
constexpr std::int64_t GteDivideOne = 0x20000;
constexpr std::int64_t GteScreenMin = -0x400;
constexpr std::int64_t GteScreenMax = 0x3FF;
constexpr std::int32_t GteFractionShift = 16;

} // namespace

std::int32_t EffectCamera::distance() const {
  return fixed_ ? FixedProjection : view_.projection;
}

// GsWSMATRIX: the battle's camera or, after setup_fixed_camera, the effects' fixed one (no turn,
// FixedDistance ahead).
EffectMatrix EffectCamera::worldToScreen() const {
  if (!fixed_) {
    return view_.camera;
  }
  EffectMatrix fixed;
  fixed.t = {.x = 0, .y = 0, .z = FixedDistance};
  return fixed;
}

// The GTE's perspective transform (RTPS): the flags' error bit (31) is set when a step saturates.
EffectProjection EffectCamera::projection(const EffectVector& world) const {
  const EffectMatrix camera = worldToScreen();
  const EffectVector turned = fx::apply(camera, fx::toShort(world));
  bool fault = false;
  const auto limited = [&](std::int64_t value, std::int64_t lo, std::int64_t hi) {
    fault = fault || value < lo || value > hi;
    return std::clamp(value, lo, hi);
  };
  const std::int64_t x =
      limited(std::int64_t{turned.x} + camera.t.x, -GteVectorLimit, GteVectorLimit);
  const std::int64_t y =
      limited(std::int64_t{turned.y} + camera.t.y, -GteVectorLimit, GteVectorLimit);
  const std::int64_t z = limited(std::int64_t{turned.z} + camera.t.z, 0, GteDepthLimit);
  const std::int64_t h = distance();
  fault = fault || h >= z * 2;
  const std::int64_t q =
      h < z * 2 ? std::min((((h * GteDivideOne) / z) + 1) / 2, GteDivideLimit) : GteDivideLimit;
  const auto screen = [&](std::int64_t value) {
    return static_cast<std::int32_t>(
        limited((value * q) >> GteFractionShift, GteScreenMin, GteScreenMax));
  };
  const EffectScreenPoint pixel{.x = screen(x), .y = screen(y)};
  return {.pixel = pixel, .depth = static_cast<std::int32_t>(z), .fault = fault};
}

// worldPosToScreenPos: a world point's pixel from the projection's centre and its view depth (SZ).
std::pair<EffectScreenPoint, std::int32_t> EffectCamera::project(const EffectVector& world) const {
  const EffectProjection projected = projection(world);
  return {projected.pixel, projected.depth};
}

} // namespace dwe::game::battle
