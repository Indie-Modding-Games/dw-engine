#pragma once

#include <dwe/assets/indexed_image.hpp>
#include <dwe/signs/sign_painter.hpp>

#include <cstdint>

// The pixels a sign changed, kept as patches so a map can take them without painting again.
namespace dwe::signs::painter {

SignPatch patchOf(const assets::IndexedImage& image, SignTarget::Kind kind,
                  std::int32_t bitsPerPixel, std::int32_t page, const PixelRect& rect);

// Writes a patch's indices into the image; the pixels outside the image are skipped.
void writePatch(assets::IndexedImage& image, const SignPatch& patch);

} // namespace dwe::signs::painter
