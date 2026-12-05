#pragma once

#include <IndexedImage.hpp>
#include <Renderer.hpp>

#include <map/MapContent.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dwe::render {

// HD scenery reads the background's colours, not its indices: the background, and the sprite
// textures that index its palettes, with the palette shown now (the fade's mix, as map.slang's
// texelAt makes it), so the smooth filter reads one texel per tap.
class MapResolvedColors {
public:
  explicit MapResolvedColors(Renderer& renderer) : renderer_(&renderer) {}

  enum class Outcome : std::uint8_t {
    // The palette did not change.
    Kept,
    // The background's colours are new.
    Changed,
    // The background's colours could not be made or updated.
    Failed,
  };
  // Makes or updates the colours for `palette`. At load time a new texture is uploaded at once;
  // later it is queued.
  Outcome resolve(const MapContent& content, std::span<const assets::PaletteColor> palette,
                  bool atLoad);
  // The indices changed: the next resolve makes the colours again.
  void forget() { palette_.clear(); }
  void release();

  [[nodiscard]] TextureId background() const { return background_; }
  // A sprite texture's colours; invalid for one that does not index the palettes.
  [[nodiscard]] TextureId sprite(std::size_t texture) const {
    return texture < sprites_.size() ? sprites_[texture] : TextureId{};
  }

private:
  // Makes or updates `texture` with the colours of `indices` (width x height) in `palette`.
  bool resolveInto(TextureId& texture, rhi::Extent extent, std::span<const std::uint8_t> indices,
                   std::span<const assets::PaletteColor> palette, bool atLoad);

  Renderer* renderer_;
  TextureId background_{};
  std::vector<TextureId> sprites_;
  // The palette resolved last, and the texels of the last texture resolved.
  std::vector<assets::PaletteColor> palette_;
  std::vector<assets::PaletteColor> texels_;
};

} // namespace dwe::render
