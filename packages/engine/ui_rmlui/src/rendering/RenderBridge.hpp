#pragma once

#include <UiHostGfx.hpp>

#include <RmlUi/Core/RenderInterface.h>

#include <memory>
#include <utility>

#include "rendering/DrawRecorder.hpp"
#include "rendering/TextureStore.hpp"
#include "rml_interfaces.hpp"

namespace dwe::ui {

// RmlUi's render interface. When the host draws, it creates real textures and records each
// frame's draws in the backend's draw list; headless (tests, tools), it only answers what layout
// needs: texture sizes.
class RenderBridge final : public Rml::RenderInterface {
public:
  RenderBridge(TextureSources& sources, const HostGfx& gfx, const HostLog& log);

  // Forgets the last frame's draws, before RmlUi renders the next one, and swaps in the smoothed
  // pixels of the images whose smoothing finished (LoadTexture).
  void beginFrame();

  Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> vertices,
                                              Rml::Span<const int> indices) override;
  void RenderGeometry(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation,
                      Rml::TextureHandle texture) override;
  void ReleaseGeometry(Rml::CompiledGeometryHandle geometry) override;
  Rml::TextureHandle LoadTexture(Rml::Vector2i& dimensions, const Rml::String& source) override;
  Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> source,
                                     Rml::Vector2i dimensions) override;
  void ReleaseTexture(Rml::TextureHandle texture) override;
  void EnableScissorRegion(bool enable) override;
  void SetScissorRegion(Rml::Rectanglei region) override;
  void SetTransform(const Rml::Matrix4f* transform) override;

  [[nodiscard]] bool drawsSharp(Rml::TextureHandle texture) const {
    return textures_.drawsSharp(texture);
  }
  void generateNextSharp() { textures_.generateNextSharp(); }
  // The draws of the frame RmlUi rendered last.
  [[nodiscard]] UiDrawList drawList() const { return draws_.drawList(); }

private:
  HandleCounter handles_;
  TextureStore textures_;
  DrawRecorder draws_;
};

} // namespace dwe::ui
