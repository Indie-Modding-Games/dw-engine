#pragma once

#include <dwe/assets/indexed_image.hpp>
#include <dwe/signs/sign_font.hpp>
#include <dwe/signs/sign_painter.hpp>

#include <span>

// One laid-out sign painted into an image: the clear, then the letters, matched to the palette.
namespace dwe::signs::painter {

// Returns the rectangle of pixels it changed. `original`, when it has the image's size, is the
// image before any sign, whose colours around the sign the paint may use.
PixelRect paintLaidOut(assets::IndexedImage& image, std::span<const assets::PaletteColor> palette,
                       const Sign& sign, const SignTextLayout& layout, const SignFont& font,
                       const assets::IndexedImage* original);

} // namespace dwe::signs::painter
