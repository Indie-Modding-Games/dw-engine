#include "rendering/DrawRecorder.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <span>

namespace dwe::ui {

static_assert(sizeof(Rml::Vertex) == sizeof(UiVertex));
static_assert(offsetof(Rml::Vertex, position) == offsetof(UiVertex, x));
static_assert(offsetof(Rml::Vertex, colour) == offsetof(UiVertex, rgba));
static_assert(offsetof(Rml::Vertex, tex_coord) == offsetof(UiVertex, u));

DrawRecorder::~DrawRecorder() {
  for (const auto& [handle, geometry] : geometries_) {
    gfx_->releaseGeometry(geometry);
  }
}

void DrawRecorder::beginFrame() {
  frame_.draws.clear();
  if (frame_.transform == nullptr) {
    frame_.transforms.clear();
    return;
  }
  const std::array<float, 16> kept = frame_.transforms.back();
  frame_.transforms.clear();
  frame_.transform = frame_.transforms.emplace_back(kept).data();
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
  geometries_.emplace(handle, *geometry);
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
  std::uint32_t flags = frame_.scissorEnabled ? UiDrawScissor : 0U;
  flags |= textures_->drawsSharp(texture) ? UiDrawSharp : 0U;
  flags |= frame_.transform != nullptr ? UiDrawXform4 : 0U;
  UiDrawItem& item = frame_.draws.emplace_back(UiDrawItem{
      .geom = found->second,
      .tex = texture == 0 ? UiTextureId{0} : textures_->drawn(texture),
      .translate = {translation.x, translation.y},
      .affine = {},
      .scissor = {},
      .flags = flags,
      .xform4 = frame_.transform,
  });
  std::ranges::copy(IdentityAffine, std::begin(item.affine));
  std::ranges::copy(frame_.scissor, std::begin(item.scissor));
}

void DrawRecorder::release(Rml::CompiledGeometryHandle geometry) {
  const auto found = geometries_.find(geometry);
  if (found == geometries_.end()) {
    return;
  }
  gfx_->releaseGeometry(found->second);
  geometries_.erase(found);
}

void DrawRecorder::setScissor(Rml::Rectanglei region) {
  frame_.scissor = {region.Left(), region.Top(), std::max(region.Width(), 0),
                    std::max(region.Height(), 0)};
}

void DrawRecorder::setTransform(const Rml::Matrix4f* transform) {
  if (transform == nullptr) {
    frame_.transform = nullptr;
    return;
  }
  std::array<float, 16>& kept = frame_.transforms.emplace_back();
  std::memcpy(kept.data(), transform->data(), sizeof(kept));
  frame_.transform = kept.data();
}

UiDrawList DrawRecorder::drawList() const {
  return {.size = sizeof(UiDrawList),
          .count = static_cast<std::uint32_t>(frame_.draws.size()),
          .draws = frame_.draws.data()};
}

} // namespace dwe::ui
