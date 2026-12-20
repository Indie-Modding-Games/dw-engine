#pragma once

#include <UiHostGfx.hpp>

#include <RmlUi/Core/Types.h>
#include <RmlUi/Core/Vertex.h>

#include <array>
#include <map>
#include <memory>

#include "rendering/TextureStore.hpp"

namespace dwe::ui {

// The geometry RmlUi compiles and the draws of each frame, with the scissor and transform each
// draw had, recorded for the host. Headless, nothing is kept.
class DrawRecorder {
public:
  DrawRecorder(HostGfx& gfx, const TextureStore& textures, const HostLog& log)
      : gfx_{&gfx}, textures_{&textures}, log_{&log} {}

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
  HostGfx* gfx_;
  const TextureStore* textures_;
  const HostLog* log_;
  std::map<Rml::CompiledGeometryHandle, std::shared_ptr<const UiGeometry>> geometries_;
  bool scissorEnabled_ = false;
  UiScissor scissor_;
  std::array<float, 16> transform_ = IdentityTransform;
};

} // namespace dwe::ui
