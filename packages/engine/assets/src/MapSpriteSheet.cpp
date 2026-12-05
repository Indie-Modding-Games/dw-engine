#include <AssetsImage.hpp>
#include <MapImages.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

namespace dwe::assets {

namespace {

// The page and palette a sprite samples; palette is nullptr for the time of day's.
struct SpriteSource {
  std::size_t page = 0;
  const std::vector<PaletteColor>* palette = nullptr;
  bool timeOfDay = false;
};

// One texture per page and palette (nullptr: the time of day's).
using BuiltTextures = std::map<std::pair<std::size_t, const void*>, std::size_t>;

} // namespace

SpriteBlend spriteBlend(std::int32_t transparency) {
  switch (transparency) {
  case 0:
    return SpriteBlend::Average;
  case 1:
    return SpriteBlend::Add;
  case 2:
    return SpriteBlend::Subtract;
  case 3:
    return SpriteBlend::AddQuarter;
  default:
    return SpriteBlend::Opaque;
  }
}

std::int32_t mapSpriteOrderValue(const MapSprite& sprite, float viewDepth) {
  if (sprite.position.y == MapOrder::BehindEverythingY) {
    return MapOrder::BehindEverything;
  }
  const auto order = static_cast<std::int32_t>(std::floor(viewDepth / MapOrderingTableStep));
  if (order < MapOrder::Nearest) {
    return MapOrder::Nearest;
  }
  return order >= MapOrder::Limit ? MapOrder::Farthest : order;
}

const std::vector<PaletteColor>*
mapClutPalette(std::int32_t clut, std::span<const MapTexturePage> pages,
               std::span<const std::vector<PaletteColor>> backgroundPalettes) {
  using Layout = MapVramLayout;
  if (clut < 0) {
    return backgroundPalettes.empty() ? nullptr : &backgroundPalettes.front();
  }
  if (clut < Layout::FourBitCluts) {
    const auto firstFourBit = std::ranges::find_if(
        pages, [](const MapTexturePage& page) { return page.bitsPerPixel == 4; });
    if (firstFourBit == pages.end() || std::cmp_greater_equal(clut, firstFourBit->cluts.size())) {
      return nullptr;
    }
    return &firstFourBit->cluts[static_cast<std::size_t>(clut)];
  }
  const std::int32_t row = clut + Layout::ClutRowBase;
  // loadMapImage1 uploads an 8-bit page's CLUT unless it is for the time of day's row, in entry
  // order: the last entry with the row wins.
  for (const MapTexturePage& page : std::views::reverse(pages)) {
    if (page.bitsPerPixel == 8 && page.clutRow == row && row != Layout::TimeOfDayRow &&
        !page.cluts.empty()) {
      return &page.cluts.front();
    }
  }
  const std::int32_t background = row - Layout::FirstBackgroundPaletteRow;
  if (background >= 0 && std::cmp_less(background, backgroundPalettes.size())) {
    return &backgroundPalettes[static_cast<std::size_t>(background)];
  }
  return nullptr;
}

namespace {

std::optional<SpriteSource>
spriteSource(const MapSprite& sprite, std::span<const MapTexturePage> pages,
             std::span<const std::vector<PaletteColor>> backgroundPalettes) {
  using Layout = MapVramLayout;
  const bool timeOfDay = sprite.clut < 0;
  const bool fourBit = !timeOfDay && sprite.clut < Layout::FourBitCluts;
  const std::int32_t bitsPerPixel = fourBit ? 4 : 8;
  const std::int32_t pageWidth = fourBit ? Layout::FourBitPageWidth : Layout::EightBitPageWidth;
  const std::int32_t vramX = Layout::FirstPageX + ((sprite.texX / MapPageTexels) * pageWidth);
  const auto page = std::ranges::find_if(pages, [&](const MapTexturePage& candidate) {
    return candidate.bitsPerPixel == bitsPerPixel && candidate.vramX == vramX;
  });
  // The fixed palette a CLUT reference reads, or nullptr when nothing was uploaded there. clut -1
  // is not fixed.
  const std::vector<PaletteColor>* palette =
      timeOfDay ? nullptr : mapClutPalette(sprite.clut, pages, backgroundPalettes);
  const bool resolved = timeOfDay ? !backgroundPalettes.empty() : palette != nullptr;
  if (page == pages.end() || !resolved || sprite.texX < 0 || sprite.texY < 0) {
    return std::nullopt;
  }
  return SpriteSource{.page = static_cast<std::size_t>(page - pages.begin()),
                      .palette = palette,
                      .timeOfDay = timeOfDay};
}

MapSpriteSheet::Texture spriteTexture(const MapTexturePage& page, const SpriteSource& source) {
  MapSpriteSheet::Texture texture;
  texture.timeOfDayPalette = source.timeOfDay;
  if (source.timeOfDay) {
    texture.indices = {.width = page.image.width,
                       .height = page.image.height,
                       .indices = page.image.indices,
                       .palette = {}};
  } else {
    texture.colors = applyPalette(page.image, *source.palette);
  }
  return texture;
}

std::size_t textureOf(MapSpriteSheet& sheet, BuiltTextures& built,
                      std::span<const MapTexturePage> pages, const SpriteSource& source) {
  const auto key = std::pair{source.page, static_cast<const void*>(source.palette)};
  auto found = built.find(key);
  if (found == built.end()) {
    sheet.textures.push_back(spriteTexture(pages[source.page], source));
    found = built.emplace(key, sheet.textures.size() - 1).first;
  }
  return found->second;
}

} // namespace

MapSpriteSheet buildMapSpriteSheet(std::span<const MapSprite> sprites,
                                   std::span<const MapTexturePage> pages,
                                   std::span<const std::vector<PaletteColor>> backgroundPalettes) {
  MapSpriteSheet sheet;
  BuiltTextures built;
  for (const MapSprite& sprite : sprites) {
    MapSpriteSheet::Placement placement{
        .texture = MapSpriteSheet::NoTexture, .texel = {}, .size = {}};
    if (const auto source = spriteSource(sprite, pages, backgroundPalettes)) {
      placement = {
          .texture = textureOf(sheet, built, pages, *source),
          .texel = {sprite.texX % MapPageTexels, sprite.texY % MapPageTexels},
          .size = {sprite.width, sprite.height},
      };
    }
    sheet.placements.push_back(placement);
  }
  return sheet;
}

} // namespace dwe::assets
