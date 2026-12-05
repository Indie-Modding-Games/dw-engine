#pragma once

#include <Renderer.hpp>
#include <UiRenderer.hpp>
#include <UpscaleCache.hpp>

#include <RmlUi/Core/Types.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>

#include "rendering/ImageSmoother.hpp"
#include "rml_interfaces.hpp"
#include "ui_renderer_impl.hpp"

namespace dwe::ui {

// The handles RmlUi gets for geometry, and for textures when headless: one count, so none repeats.
struct HandleCounter {
  std::uintptr_t next = 1;
  std::uintptr_t take() { return next++; }
};

// The UI's textures: images from the texture sources (smoothed when a source asks), the textures
// RmlUi generates (font atlases, minimaps) and the renderer textures the game lends. Headless, a
// texture is only a handle with its size.
class TextureStore {
public:
  TextureStore(TextureSources& sources, UiRenderer::Impl* gpu, HandleCounter& handles);

  Rml::TextureHandle load(Rml::Vector2i& dimensions, const Rml::String& source);
  Rml::TextureHandle generate(Rml::Span<const Rml::byte> source, Rml::Vector2i dimensions);
  void release(Rml::TextureHandle texture);
  // rml.slang sharpUv: pixel-art sources and the texture after generateNextSharp (the font atlas).
  [[nodiscard]] bool drawsSharp(Rml::TextureHandle texture) const {
    return sharp_.contains(texture);
  }
  void generateNextSharp() { nextGeneratedSharp_ = true; }
  // The renderer texture a handle draws: its smoothed one once there is one.
  [[nodiscard]] render::TextureId drawn(Rml::TextureHandle texture) const;
  // Makes a texture of each finished smoothing, drawn from then on instead of its image's.
  void finishSmoothings();
  [[nodiscard]] ImageSmoother& smoother() { return smoother_; }

private:
  // A texture for premultiplied RGBA pixels: a renderer texture, or a plain handle when headless.
  Rml::TextureHandle create(Rml::Vector2i dimensions, std::span<const std::byte> pixels);
  [[nodiscard]] std::optional<Rml::TextureHandle> borrowed(Rml::Vector2i& dimensions,
                                                           const Rml::String& source) const;
  Rml::TextureHandle loadImage(Rml::Vector2i& dimensions, const Rml::String& source);

  TextureSources* sources_;
  UiRenderer::Impl* gpu_;
  HandleCounter* handles_;
  // The textures of the disc's pixel art (TextureSources::isPixelArt), drawn with sharp texel
  // edges.
  std::set<Rml::TextureHandle> sharp_;
  bool nextGeneratedSharp_ = false;
  ImageSmoother smoother_;
  // The smoothed textures, drawn instead of the handles' own.
  std::map<Rml::TextureHandle, render::TextureId> smoothed_;
};

} // namespace dwe::ui
