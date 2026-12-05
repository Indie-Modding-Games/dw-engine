#pragma once

#include <CoreMath.hpp>
#include <RhiTypes.hpp>
#include <UiRenderer.hpp>

#include <RmlUi/Core/Types.h>
#include <RmlUi/Core/Vertex.h>

#include <map>
#include <memory>

#include "rendering/TextureStore.hpp"
#include "ui_renderer_impl.hpp"

namespace dwe::ui {

// The geometry RmlUi compiles and the draws of each frame, with the scissor and transform each
// draw had, recorded for the UiRenderer. Headless, nothing is kept.
class DrawRecorder {
public:
  DrawRecorder(UiRenderer::Impl* gpu, const TextureStore& textures)
      : gpu_{gpu}, textures_{&textures} {}

  // Forgets the last frame's draws.
  void beginFrame();
  void compile(Rml::CompiledGeometryHandle handle, Rml::Span<const Rml::Vertex> vertices,
               Rml::Span<const int> indices);
  void record(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation,
              Rml::TextureHandle texture);
  void release(Rml::CompiledGeometryHandle geometry) { geometries_.erase(geometry); }
  void enableScissor(bool enable) { scissorEnabled_ = enable; }
  void setScissor(Rml::Rectanglei region);
  void setTransform(const Rml::Matrix4f* transform);

private:
  UiRenderer::Impl* gpu_;
  const TextureStore* textures_;
  std::map<Rml::CompiledGeometryHandle, std::shared_ptr<const UiGeometry>> geometries_;
  bool scissorEnabled_ = false;
  rhi::Rect scissor_;
  glm::mat4 transform_{1.0F};
};

} // namespace dwe::ui
