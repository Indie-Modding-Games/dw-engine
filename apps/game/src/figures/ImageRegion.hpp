#pragma once

#include <ModelData.hpp>
#include <RhiTypes.hpp>

#include <cstddef>
#include <vector>

namespace dwe::app {

// The RGBA8 pixels of a region of an image; empty when it does not fit.
std::vector<std::byte> imageRegionOf(const assets::Image& image, const rhi::Rect& region);

} // namespace dwe::app
