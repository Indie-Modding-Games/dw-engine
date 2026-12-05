#pragma once

#include <upscale/UpscaleWork.hpp>

namespace dwe::render {

// The image at twice its size by directional cubic convolution steered by the guidance: the
// source's texels at the even pixels, then the diagonal centres, then the pixels between two
// texels of a row or a column. Classes never mix.
Work doubled(const Work& source);

} // namespace dwe::render
