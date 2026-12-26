#pragma once

#include <doctest/doctest.h>
#include <lodepng.h>

#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace dwe::assets::testing {

using PaletteColor = std::array<unsigned char, 3>;

// `count` palette entries, entry e red e.
inline std::vector<PaletteColor> redsByEntry(std::size_t count) {
  std::vector<PaletteColor> colors;
  while (colors.size() < count) {
    colors.push_back({static_cast<unsigned char>(colors.size()), 0, 0});
  }
  return colors;
}

// An 8-bit palette PNG of opaque colours whose pixels are `indices`, row by row.
inline std::vector<std::byte> palettePng(unsigned width, unsigned height,
                                         const std::vector<unsigned char>& indices,
                                         std::span<const PaletteColor> colors) {
  lodepng::State state;
  for (LodePNGColorMode* mode : {&state.info_png.color, &state.info_raw}) {
    mode->colortype = LCT_PALETTE;
    mode->bitdepth = 8;
    for (const auto& [red, green, blue] : colors) {
      REQUIRE(lodepng_palette_add(mode, red, green, blue, 255) == 0);
    }
  }
  state.encoder.auto_convert = 0;
  std::vector<unsigned char> png;
  REQUIRE(lodepng::encode(png, indices, width, height, state) == 0);
  const auto bytes = std::as_bytes(std::span{png});
  return {bytes.begin(), bytes.end()};
}

// The same with every pixel of one index.
inline std::vector<std::byte> flatPalettePng(unsigned width, unsigned height, unsigned char index,
                                             std::span<const PaletteColor> colors) {
  return palettePng(width, height, std::vector<unsigned char>(std::size_t{width} * height, index),
                    colors);
}

} // namespace dwe::assets::testing
