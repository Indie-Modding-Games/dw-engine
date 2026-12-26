#pragma once

#include <AssetsImage.hpp>

namespace dwe::app {

// The mist's picture (mistImage) for a map with a finished picture: its pattern of dots melted into
// greys and its last rows into its first ones, so it repeats with no line, with the mean and the
// brightest value it had. Read with rhi::SamplerKind::LinearRepeat. A picture with opaque texels
// comes back as it is.
[[nodiscard]] assets::Image softMist(const assets::Image& picture);

// How little colour a mist has, from 0 to 1: white or grey air is 1, a red smoke 0.
[[nodiscard]] float mistGrey(const assets::Image& picture);

// The strongest colour of a mist's brightest texel, from 0 to 1.
[[nodiscard]] float mistPeak(const assets::Image& picture);

} // namespace dwe::app
