#pragma once

#include <CoreError.hpp>
#include <RhiPipeline.hpp>

namespace dwe::render {

class Renderer;

// The pipelines of a map in layers.
struct MapLayeredPipelines {
  // map_layers.slang into the ground's target: what is farthest, and what goes over it.
  rhi::GraphicsPipeline base;
  rhi::GraphicsPipeline over;
  // map_current.slang, over the ground in its target.
  rhi::GraphicsPipeline current;
  // map_water.slang, over the ground in its target.
  rhi::GraphicsPipeline water;
  // map_flow.slang, over both.
  rhi::GraphicsPipeline flows;
  // map_fall.slang, over them.
  rhi::GraphicsPipeline falls;
  // The pieces, behind the characters that are nearer.
  rhi::GraphicsPipeline pieces;
  // map_cover.slang: over the characters, and the depth it leaves for what is drawn later.
  rhi::GraphicsPipeline cover;
  rhi::GraphicsPipeline coverDepth;

  static core::Result<MapLayeredPipelines> create(Renderer& renderer);
};

} // namespace dwe::render
