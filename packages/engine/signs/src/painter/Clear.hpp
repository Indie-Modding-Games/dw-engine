#pragma once

#include <dwe/assets/indexed_image.hpp>
#include <dwe/signs/sign_overlay.hpp>

#include <vector>

#include "Canvas.hpp"

// How a sign clears the old text under it before it paints its own (SignClear::Mode).
namespace dwe::signs::painter {

void clear(Canvas& canvas, const assets::IndexedImage& image, const SignClear& how,
           const PixelRect& rect);

// Diffuse: the pixels unlike the board are filled from the board's pixels next to them, a ring at
// a time from the outside in, then given the board's grain. `area` marks the pixels of the
// rectangle the clear may change.
void diffuse(Canvas& canvas, const assets::IndexedImage& image, const SignClear& how,
             const PixelRect& rect, const std::vector<bool>& area);

} // namespace dwe::signs::painter
