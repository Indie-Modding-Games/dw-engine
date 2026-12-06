#pragma once

#include <AssetsImage.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace dwe::ui {

// Writes one RGBA pixel (0xRRGGBBAA) of an image the minimap draws.
inline void putPixel(assets::Image& image, std::uint32_t x, std::uint32_t y, std::uint32_t rgba) {
  constexpr std::uint32_t BytesPerPixel = 4;
  const std::size_t offset = ((static_cast<std::size_t>(y) * image.width) + x) * BytesPerPixel;
  constexpr std::uint32_t ByteMask = 0xFF;
  constexpr std::array<int, 4> Shifts{24, 16, 8, 0};
  for (std::size_t channel = 0; channel < BytesPerPixel; ++channel) {
    image.pixels[offset + channel] =
        static_cast<std::byte>((rgba >> Shifts.at(channel)) & ByteMask);
  }
}

// A transparent square image of side `size`.
inline assets::Image blankSquare(std::uint32_t size) {
  assets::Image image{.width = size, .height = size, .pixels = {}};
  image.pixels.resize(static_cast<std::size_t>(size) * size * 4);
  return image;
}

} // namespace dwe::ui
