#pragma once

#include <MapColors.hpp>
#include <RhiBindless.hpp>

#include <array>
#include <cstdint>

namespace dwe::render {

// The scenery's grade in map.slang's push constants (MapGrade): graded 0 draws the colours as they
// are (the bars, a neutral grade).
struct MapPushGrade {
  std::uint32_t graded = 0;
  float foliageHue = 0.0F;
  float foliage = 0.0F;
  float saturation = 1.0F;
  float gainRed = 1.0F;
  float gainGreen = 1.0F;
  float gainBlue = 1.0F;
  float lift = 0.0F;
};

// The upscaled background's variant textures and weights, for Sampling::UpscaledPrefilter, and
// where the background's texel u falls in them: u * scale + shift.
struct MapPushUpscaled {
  std::array<std::uint32_t, 3> textures{rhi::TextureId::InvalidIndex, rhi::TextureId::InvalidIndex,
                                        rhi::TextureId::InvalidIndex};
  std::array<float, 3> weights{};
  float scale = 2.0F;
  float shift = 0.0F;
};

// map.slang's push constants, field for field.
struct MapPush {
  float pixelsPerTexel = 1.0F;
  float fade = 0.0F;
  // A TexelFilter, as the shader's uint.
  std::uint32_t texels = 0;
  // The palette rows faded from and to.
  std::uint32_t fromRow = 0;
  std::uint32_t toRow = 0;
  MapPushGrade grade{};
  // HD scenery's filtered background for Sampling::Screen and CutoutScreen, and where it has the
  // window's top-left pixel (MapHdTarget::screenShift).
  std::uint32_t screen = rhi::TextureId::InvalidIndex;
  std::uint32_t screenShiftX = 0;
  std::uint32_t screenShiftY = 0;
  MapPushUpscaled upscaled{};
};
static_assert(sizeof(MapPush) == 24 * sizeof(std::uint32_t));

// The push constants of a draw with the scenery's grade.
inline MapPush withGrade(MapPush push, const MapGrade& grade) {
  if (grade.neutral()) {
    push.grade.graded = 0;
    return push;
  }
  push.grade = {.graded = 1,
                .foliageHue = grade.foliageHue / 360.0F,
                .foliage = grade.foliage,
                .saturation = grade.saturation,
                .gainRed = grade.gain.r,
                .gainGreen = grade.gain.g,
                .gainBlue = grade.gain.b,
                .lift = grade.lift};
  return push;
}

// The push constants of a draw reading the palette rows the colours fade between, `fade` of the
// way.
inline MapPush colorPush(const MapColors& colors, float pixelsPerTexel, double fade) {
  return MapPush{.pixelsPerTexel = pixelsPerTexel,
                 .fade = static_cast<float>(fade),
                 .texels = 0,
                 .fromRow = colors.fade().fromRow(),
                 .toRow = colors.fade().toRow()};
}

} // namespace dwe::render
