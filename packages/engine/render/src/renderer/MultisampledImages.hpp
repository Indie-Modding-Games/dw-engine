#pragma once

#include <CoreError.hpp>
#include <RhiDevice.hpp>
#include <RhiImage.hpp>
#include <RhiTypes.hpp>
#include <SceneTextures.hpp>

namespace dwe::render {

// The multisampled color and depth a scene draws into, averaged into its target at the end of its
// pass.
struct MultisampledImages {
  rhi::Image color;
  rhi::Image depth;
};

// Both images `extent` big; the error of the color, else of the depth, when one cannot be made.
core::Result<MultisampledImages> makeMultisampled(rhi::Device& device, rhi::Extent extent,
                                                  const TargetFormats& formats);

} // namespace dwe::render
