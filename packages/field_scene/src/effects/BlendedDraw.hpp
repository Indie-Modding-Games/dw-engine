#pragma once

#include <CoreError.hpp>
#include <RenderDrawer.hpp>
#include <RhiPipeline.hpp>

#include <glm/glm.hpp>

#include <initializer_list>
#include <span>
#include <utility>
#include <vector>

namespace dwe::app {

// The pipelines of a drawer of blended primitives, one per blend mode in that order, each made by
// make (a function of the blend mode); the first that fails fails them all.
template <typename Make>
core::Result<std::vector<rhi::GraphicsPipeline>>
makeBlendPipelines(const Make& make, std::initializer_list<rhi::BlendMode> modes) {
  std::vector<rhi::GraphicsPipeline> pipelines;
  for (const rhi::BlendMode mode : modes) {
    auto pipeline = make(mode);
    if (!pipeline) {
      return std::unexpected{pipeline.error()};
    }
    pipelines.push_back(std::move(*pipeline));
  }
  return pipelines;
}

// The size of a draw's target in pixels.
inline glm::vec2 targetSize(const render::DrawContext& context) {
  return {static_cast<float>(context.extent().width), static_cast<float>(context.extent().height)};
}

// Uploads a draw's vertices and binds them; false when there are none or the upload failed.
template <typename Vertex>
bool bindVertices(const render::DrawContext& context, std::span<const Vertex> vertices) {
  if (vertices.empty()) {
    return false;
  }
  const auto upload = context.upload().upload(vertices);
  if (!upload) {
    return false;
  }
  context.commands().bindVertexBuffer(*upload);
  return true;
}

} // namespace dwe::app
