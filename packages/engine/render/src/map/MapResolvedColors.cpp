#include <CoreLog.hpp>

#include <map/MapResolvedColors.hpp>
#include <map/MapTexels.hpp>

#include <algorithm>

namespace dwe::render {

MapResolvedColors::Outcome MapResolvedColors::resolve(const MapContent& content,
                                                      std::span<const assets::PaletteColor> palette,
                                                      bool atLoad) {
  if (background_.valid() && std::ranges::equal(palette, palette_)) {
    return Outcome::Kept;
  }
  const assets::IndexedImage& background = content.background();
  if (!resolveInto(background_, {.width = background.width, .height = background.height},
                   background.indices, palette, atLoad)) {
    return Outcome::Failed;
  }
  const std::span<const MapSpriteTexture> sprites = content.sprites();
  sprites_.resize(sprites.size());
  for (std::size_t index = 0; index < sprites.size(); ++index) {
    const MapSpriteTexture& sprite = sprites[index];
    if (sprite.timeOfDayPalette &&
        !resolveInto(sprites_[index],
                     {.width = static_cast<std::uint32_t>(sprite.size.x),
                      .height = static_cast<std::uint32_t>(sprite.size.y)},
                     sprite.indices, palette, atLoad)) {
      return Outcome::Changed;
    }
  }
  palette_.assign(palette.begin(), palette.end());
  return Outcome::Changed;
}

bool MapResolvedColors::resolveInto(TextureId& texture, rhi::Extent extent,
                                    std::span<const std::uint8_t> indices,
                                    std::span<const assets::PaletteColor> palette, bool atLoad) {
  texels_.resize(indices.size());
  for (std::size_t texel = 0; texel < indices.size(); ++texel) {
    texels_[texel] = palette[indices[texel]];
  }
  const auto texels = std::as_bytes(std::span{texels_});
  if (!texture.valid()) {
    auto made = atLoad ? renderer_->createTexture(extent, texels)
                       : makeMapTexture(*renderer_, extent, texels);
    if (!made) {
      core::logWarning("map: cannot make a texture of HD scenery's colours: {}",
                       made.error().message);
      return false;
    }
    texture = *made;
    return true;
  }
  if (const auto written = renderer_->queueTextureUpdate(
          texture, {.x = 0, .y = 0, .width = extent.width, .height = extent.height}, texels);
      !written) {
    core::logWarning("map: cannot update a texture of HD scenery's colours: {}",
                     written.error().message);
    return false;
  }
  return true;
}

void MapResolvedColors::release() {
  if (background_.valid()) {
    renderer_->destroyTexture(background_);
  }
  for (const TextureId texture : sprites_) {
    if (texture.valid()) {
      renderer_->destroyTexture(texture);
    }
  }
  background_ = {};
  sprites_.clear();
  palette_.clear();
  texels_.clear();
}

} // namespace dwe::render
