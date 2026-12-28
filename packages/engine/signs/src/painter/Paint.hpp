#pragma once

#include <AssetsImage.hpp>
#include <IndexedImage.hpp>
#include <SignFont.hpp>
#include <SignsSignPainter.hpp>

#include <cstdint>
#include <functional>
#include <span>

// One laid-out sign painted into an image: the clear, then the letters, matched to the palette.
namespace dwe::signs::painter {

// Returns the rectangle of pixels it changed. `original`, when it has the image's size, is the
// image before any sign, whose colours around the sign the paint may use.
PixelRect paintLaidOut(assets::IndexedImage& image, std::span<const assets::PaletteColor> palette,
                       const Sign& sign, const SignTextLayout& layout, const SignFont& font,
                       const assets::IndexedImage* original);

// Where a sign's region goes in a sheet of words: the row of its first pixel, how many pixels one
// of the map's is, and whether a point of the map may be written on (anywhere, when null).
struct WordPlace {
  std::int32_t top = 0;
  std::int32_t scale = 1;
  std::function<bool(const PixelPoint&)> shows{};
};

// Draws one laid-out sign, without its clear, over a see-through picture.
void paintWord(assets::Image& sheet, const WordPlace& place, const Sign& sign,
               const SignTextLayout& layout, const SignFont& font);

} // namespace dwe::signs::painter
