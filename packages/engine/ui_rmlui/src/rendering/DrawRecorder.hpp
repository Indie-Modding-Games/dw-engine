#pragma once

#include <UiDrawList.hpp>
#include <UiHostGfx.hpp>

#include <RmlUi/Core/Types.h>
#include <RmlUi/Core/Vertex.h>

#include <array>
#include <deque>
#include <map>
#include <vector>

#include "rendering/TextureStore.hpp"

namespace dwe::ui {

// A frame's draws and the scissor and transform the next draw takes; a deque keeps the transforms
// the draws point at in place as it grows.
struct RecordedFrame {
  std::vector<UiDrawItem> draws;
  std::deque<std::array<float, 16>> transforms;
  const float* transform = nullptr;
  bool scissorEnabled = false;
  std::array<std::int32_t, 4> scissor{};
};

// The geometry RmlUi compiles, made by the host, and the draws of each frame with the scissor and
// transform each draw had, kept in the backend's draw list (UiDrawList.hpp) the host replays.
// Headless, nothing is kept.
class DrawRecorder {
public:
  DrawRecorder(const HostGfx& gfx, const TextureStore& textures, const HostLog& log)
      : gfx_{&gfx}, textures_{&textures}, log_{&log} {}
  DrawRecorder(const DrawRecorder&) = delete;
  DrawRecorder& operator=(const DrawRecorder&) = delete;
  DrawRecorder(DrawRecorder&&) = delete;
  DrawRecorder& operator=(DrawRecorder&&) = delete;
  // Gives the host back the geometry RmlUi did not release.
  ~DrawRecorder();

  // Forgets the last frame's draws.
  void beginFrame();
  void compile(Rml::CompiledGeometryHandle handle, Rml::Span<const Rml::Vertex> vertices,
               Rml::Span<const int> indices);
  void record(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation,
              Rml::TextureHandle texture);
  void release(Rml::CompiledGeometryHandle geometry);
  void enableScissor(bool enable) { frame_.scissorEnabled = enable; }
  void setScissor(Rml::Rectanglei region);
  void setTransform(const Rml::Matrix4f* transform);
  // The draws recorded since beginFrame.
  [[nodiscard]] UiDrawList drawList() const;

private:
  const HostGfx* gfx_;
  const TextureStore* textures_;
  const HostLog* log_;
  std::map<Rml::CompiledGeometryHandle, HostGeometry> geometries_;
  RecordedFrame frame_;
};

} // namespace dwe::ui
