#include "rendering/DrawRecorder.hpp"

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
  if (gfx_->draws()) {
    gfx_->clearDraws();
  }
}

void DrawRecorder::compile(Rml::CompiledGeometryHandle handle,
                           Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices) {
  if (!gfx_->draws() || vertices.empty() || indices.empty()) {
    return;
  }
  auto geometry = gfx_->compileGeometry(std::as_bytes(std::span{vertices.data(), vertices.size()}),
                                        std::span{indices.data(), indices.size()});
  if (!geometry) {
    // That element is not drawn; the rest of the UI is.
    log_->warning("ui: no memory for an element's geometry: {}", geometry.error().message);
    return;
  }
  geometries_.emplace(handle, std::move(*geometry));
}

void DrawRecorder::record(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation,
                          Rml::TextureHandle texture) {
  if (!gfx_->draws()) {
    return;
  }
  const auto found = geometries_.find(geometry);
  if (found == geometries_.end()) {
    return;
  }
  gfx_->record(UiDrawCall{
      .geometry = found->second,
      .translation = {translation.x, translation.y},
      .texture = texture == 0 ? UiTextureId{0} : textures_->drawn(texture),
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
    transform_ = IdentityTransform;
    return;
  }
  std::memcpy(transform_.data(), transform->data(), sizeof(transform_));
}

} // namespace dwe::ui
