#pragma once

#include <dwe/assets/indexed_image.hpp>
#include <dwe/signs/sign_overlay.hpp>

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include "Canvas.hpp"

// Matching the painted colours back to the image's palette.
namespace dwe::signs::painter {

// Picks palette indices for colours: the nearest allowed colour, weighted for the eye.
class Quantizer {
public:
  Quantizer(std::span<const assets::PaletteColor> palette, std::vector<std::uint8_t> allowed);

  [[nodiscard]] bool usable() const { return !allowed_.empty(); }
  std::uint8_t nearest(const Color& color);

private:
  std::span<const assets::PaletteColor> palette_;
  std::vector<std::uint8_t> allowed_;
  std::unordered_map<std::uint32_t, std::uint8_t> cache_;
};

// The indices a sign may paint with: the opaque ones already around the rectangle (one pixel out),
// and for SignColors other than Region every fully opaque one too.
std::vector<std::uint8_t> allowedIndices(const assets::IndexedImage& image,
                                         std::span<const assets::PaletteColor> palette,
                                         const PixelRect& around, SignColors colors);

} // namespace dwe::signs::painter
