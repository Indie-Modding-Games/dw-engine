#pragma once

#include <upscale/UpscaleWork.hpp>

namespace dwe::render {

// Melts low-contrast dither and noise: each texel becomes the weighted mean (1 2 1 / 2 4 2 / 1 2 1)
// of the texels around it of its class whose guidance differs from its own by at most `limit`.
void dedither(Work& work, float limit);

// A light adaptive sharpen of the doubled image, in the manner of contrast-adaptive sharpening:
// each pixel moves away from its four neighbours (those of its class) by an amount that shrinks
// where the guidance's luma is already near black or white or has strong contrast, so soft
// gradients gain definition and edges do not ring. The amount is decided on the guidance and
// applied alike to every channel (fades stay a linear mix of the variants).
void sharpen(Work& work, float strength);

} // namespace dwe::render
