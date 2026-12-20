#include "rendering/DrawRecorder.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <optional>
#include <span>
#include <utility>

namespace dwe::ui {

static_assert(sizeof(Rml::Vertex) == sizeof(UiVertex));
static_assert(offsetof(Rml::Vertex, position) == offsetof(UiVertex, position));
static_assert(offsetof(Rml::Vertex, colour) == offsetof(UiVertex, colour));
static_assert(offsetof(Rml::Vertex, tex_coord) == offsetof(UiVertex, texCoord));

void DrawRecorder::beginFrame() {
  if (gpu_ != nullptr) {
    gpu_->draws.clear();
  }
}

void DrawRecorder::compile(Rml::CompiledGeometryHandle handle,
                           Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices) {
  if (gpu_ == nullptr || vertices.empty() || indices.empty()) {
    return;
  }
  rhi::Device& device = gpu_->renderer->device();
  auto vertexBuffer = rhi::Buffer::createMapped(
      device, rhi::BufferUsage::Vertex, std::as_bytes(std::span{vertices.data(), vertices.size()}));
  auto indexBuffer = rhi::Buffer::createMapped(
      device, rhi::BufferUsage::Index, std::as_bytes(std::span{indices.data(), indices.size()}));
  if (!vertexBuffer || !indexBuffer) {
    // That element is not drawn; the rest of the UI is.
    core::logWarning("ui: no memory for an element's geometry: {}",
                     (vertexBuffer ? indexBuffer.error() : vertexBuffer.error()).message);
    return;
  }
  geometries_.emplace(handle, std::make_shared<const UiGeometry>(UiGeometry{
                                  .vertices = std::move(*vertexBuffer),
                                  .indices = std::move(*indexBuffer),
                                  .indexCount = static_cast<std::uint32_t>(indices.size()),
                              }));
}

void DrawRecorder::record(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation,
                          Rml::TextureHandle texture) {
  if (gpu_ == nullptr) {
    return;
  }
  const auto found = geometries_.find(geometry);
  if (found == geometries_.end()) {
    return;
  }
  gpu_->draws.push_back(UiDraw{
      .geometry = found->second,
      .translation = {translation.x, translation.y},
      .texture = texture == 0 ? gpu_->renderer->whiteTexture() : textures_->drawn(texture),
      .sharp = textures_->drawsSharp(texture),
      .scissor = scissorEnabled_ ? std::optional{scissor_} : std::nullopt,
      .transform = transform_,
  });
}

void DrawRecorder::setScissor(Rml::Rectanglei region) {
  scissor_ = {.x = region.Left(),
              .y = region.Top(),
              .width = static_cast<std::uint32_t>(std::max(region.Width(), 0)),
              .height = static_cast<std::uint32_t>(std::max(region.Height(), 0))};
}

void DrawRecorder::setTransform(const Rml::Matrix4f* transform) {
  if (transform == nullptr) {
    transform_ = glm::mat4{1.0F};
    return;
  }
  std::memcpy(&transform_, transform->data(), sizeof(transform_));
}

} // namespace dwe::ui
