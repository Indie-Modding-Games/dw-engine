#pragma once

#include <dwe/signs/sign_overlay.hpp>

#include <vector>

#include "Canvas.hpp"

namespace dwe::signs::painter {

// The fill of a diffuse clear is smooth, and a smooth patch on a grainy board shows as a flat
// stain once matched to the palette: each filled pixel (removed) takes the grain of a board pixel
// picked from the area (by a fixed hash, so the result is the same on every load), its difference
// from the board's mean colour. Board pixels further than `tolerance` from the mean are a frame,
// a crack or a leftover shadow, not grain.
void addGrain(Canvas& canvas, const PixelRect& rect, const std::vector<bool>& area,
              const std::vector<bool>& removed, float tolerance);

} // namespace dwe::signs::painter
