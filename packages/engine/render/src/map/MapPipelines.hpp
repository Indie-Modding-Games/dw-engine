#pragma once

#include <CoreError.hpp>
#include <MapImages.hpp>
#include <RhiPipeline.hpp>

namespace dwe::render {

class Renderer;

inline constexpr rhi::DepthState MapDepthTested{
    .test = true, .write = false, .compare = rhi::CompareOp::LessOrEqual};
inline constexpr rhi::DepthState MapDepthWritten{
    .test = true, .write = true, .compare = rhi::CompareOp::LessOrEqual};

// map.slang's pipelines: the background (and the bars) without depth, and the depth layers'
// sprites and the billboards with depth, one per blend.
struct MapPipelines {
  rhi::GraphicsPipeline background;
  rhi::GraphicsPipeline opaque;
  rhi::GraphicsPipeline alpha;
  rhi::GraphicsPipeline additive;
  rhi::GraphicsPipeline subtractive;
  rhi::GraphicsPipeline darken;

  static core::Result<MapPipelines> create(Renderer& renderer);
  [[nodiscard]] const rhi::GraphicsPipeline& of(assets::SpriteBlend blend) const;
};

} // namespace dwe::render
