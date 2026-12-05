#include <CoreLog.hpp>

#include <map/MapContent.hpp>
#include <map/MapTexels.hpp>

namespace dwe::render {

core::Result<void> MapContent::loadBackground(const assets::IndexedImage& background,
                                              glm::vec2 size) {
  auto texture = renderer_->createTexture({.width = background.width, .height = background.height},
                                          indexTexels(background.indices));
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  backgroundIndices_ = *texture;
  background_ = {.width = background.width,
                 .height = background.height,
                 .indices = background.indices,
                 .palette = {}};
  backgroundSize_ = size;
  return {};
}

core::Result<void> MapContent::loadSprites(const assets::MapImages& images) {
  // One texture per sheet texture, shared by every variant: time-of-day sprites index the palette
  // texture.
  for (const assets::MapSpriteSheet::Texture& source : images.sprites.textures) {
    const rhi::Extent extent{.width = source.width(), .height = source.height()};
    auto texture = source.timeOfDayPalette
                       ? renderer_->createTexture(extent, indexTexels(source.indices.indices))
                       : renderer_->createTexture(extent, source.colors.pixels);
    if (!texture) {
      return std::unexpected{texture.error()};
    }
    sprites_.push_back(
        {.id = *texture,
         .size = {static_cast<float>(extent.width), static_cast<float>(extent.height)},
         .timeOfDayPalette = source.timeOfDayPalette,
         .indices =
             source.timeOfDayPalette ? source.indices.indices : std::vector<std::uint8_t>{}});
  }
  placements_ = images.sprites.placements;
  cutouts_ = MapCutouts{images};
  return {};
}

bool MapContent::update(const assets::MapImages& images) {
  bool ok =
      rewriteMapTexture(*renderer_, backgroundIndices_,
                        {.width = images.background.width, .height = images.background.height},
                        indexTexels(images.background.indices));
  // The signs changed some pixels of the background and of its cut-outs alike.
  cutouts_ = MapCutouts{images};
  background_.indices = images.background.indices;
  return updateSprites(images) && ok;
}

bool MapContent::updateSprites(const assets::MapImages& images) {
  bool ok = true;
  for (std::size_t index = 0; index < sprites_.size(); ++index) {
    const assets::MapSpriteSheet::Texture& source = images.sprites.textures[index];
    MapSpriteTexture& sprite = sprites_[index];
    if (source.timeOfDayPalette != sprite.timeOfDayPalette ||
        static_cast<float>(source.width()) != sprite.size.x ||
        static_cast<float>(source.height()) != sprite.size.y) {
      core::logWarning("map: sprite texture {} changed shape; left as it was", index);
      ok = false;
      continue;
    }
    if (source.timeOfDayPalette) {
      sprite.indices = source.indices.indices;
    }
    const rhi::Extent extent{.width = source.width(), .height = source.height()};
    ok =
        (source.timeOfDayPalette
             ? rewriteMapTexture(*renderer_, sprite.id, extent, indexTexels(source.indices.indices))
             : rewriteMapTexture(*renderer_, sprite.id, extent, source.colors.pixels)) &&
        ok;
  }
  return ok;
}

void MapContent::release() {
  if (backgroundIndices_.valid()) {
    renderer_->destroyTexture(backgroundIndices_);
  }
  for (const MapSpriteTexture& sprite : sprites_) {
    renderer_->destroyTexture(sprite.id);
  }
  backgroundIndices_ = {};
  background_ = {};
  sprites_.clear();
  placements_.clear();
  cutouts_ = {};
}

} // namespace dwe::render
