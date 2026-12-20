#pragma once

#include <UiRenderer.hpp>
#include <UpscaleCache.hpp>

#include <RmlUi/Core/RenderInterface.h>

#include <memory>
#include <utility>

#include "rendering/DrawRecorder.hpp"
#include "rendering/TextureStore.hpp"
#include "rml_interfaces.hpp"

namespace dwe::ui {

// RmlUi's render interface. With a UiRenderer, it creates real textures and records each frame's
// draws for it; headless (tests, tools), it only answers what layout needs: texture sizes.
class RenderBridge final : public Rml::RenderInterface {
public:
  RenderBridge(TextureSources& sources, UiRenderer* renderer);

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
  // Where the images a source asks to smooth (TextureSources::isSmoothed) keep their upscaled
  // pixels.
  void setUpscaleCache(std::shared_ptr<const render::UpscaleCache> cache) {
    textures_.smoother().setCache(std::move(cache));
  }

private:
  HandleCounter handles_;
  TextureStore textures_;
  DrawRecorder draws_;
};

} // namespace dwe::ui
