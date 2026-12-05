#include <renderer/MultisampledImages.hpp>

#include <utility>

namespace dwe::render {

core::Result<MultisampledImages> makeMultisampled(rhi::Device& device, rhi::Extent extent,
                                                  const TargetFormats& formats) {
  auto color = rhi::Image::create(device, {.extent = extent,
                                           .format = formats.color,
                                           .usage = rhi::ImageUsage::ColorTarget,
                                           .samples = formats.samples});
  auto depth = rhi::Image::create(device, {.extent = extent,
                                           .format = formats.depth,
                                           .usage = rhi::ImageUsage::DepthTarget,
                                           .samples = formats.samples});
  if (!color) {
    return std::unexpected{color.error()};
  }
  if (!depth) {
    return std::unexpected{depth.error()};
  }
  return MultisampledImages{.color = std::move(*color), .depth = std::move(*depth)};
}

} // namespace dwe::render
