#include "touch_icons.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/ui/image_reference.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

#include "core/ui/Messages.hpp"
#include "touch_icon_sheets.hpp"

namespace dwe::app::touch {

namespace {

constexpr std::size_t BytesPerPixel = 4;

static_assert(icon_sheets::ConceptIcons.size() == std::tuple_size_v<TouchIconSet>);

core::Result<render::TextureId> textureOf(render::Renderer& renderer, const assets::Image& image) {
  return renderer.createTexture({.width = image.width, .height = image.height}, image.pixels);
}

core::Result<render::TextureId> loadTexture(render::Renderer& renderer,
                                            const assets::VirtualFileSystem& files,
                                            std::string_view name) {
  const auto asset = assets::AssetId::parse(name);
  if (!asset) {
    return std::unexpected{asset.error()};
  }
  const auto image =
      ui::loadImage(files, ui::ImageReference{.asset = *asset, .palette = std::nullopt});
  if (!image) {
    return std::unexpected{image.error()};
  }
  return textureOf(renderer, *image);
}

std::optional<TouchIconSet> loadConcept(render::Renderer& renderer,
                                        const assets::VirtualFileSystem& files) {
  TouchIconSet icons{};
  for (const TouchIconConcept& picture : icon_sheets::ConceptIcons) {
    const auto texture = loadTexture(renderer, files, picture.asset);
    if (!texture) {
      core::logWarning("{}", core::formatMessage(messages::TouchIconUnread, picture.asset,
                                                 texture.error().message));
      return std::nullopt;
    }
    icons.at(std::to_underlying(picture.icon)) = *texture;
  }
  return icons;
}

// A sheet may be drawn larger than its own size, by a whole factor.
std::optional<assets::Image> cutOut(const assets::Image& sheet, std::uint32_t sheetWidth,
                                    const SheetRect& rect) {
  if (sheet.width < sheetWidth || sheet.width % sheetWidth != 0) {
    return std::nullopt;
  }
  const std::uint32_t scale = sheet.width / sheetWidth;
  if (rect.x + rect.width > sheetWidth ||
      static_cast<std::uint64_t>(rect.y + rect.height) * scale > sheet.height) {
    return std::nullopt;
  }
  assets::Image cut{.width = rect.width * scale, .height = rect.height * scale, .pixels = {}};
  const std::size_t rowBytes = static_cast<std::size_t>(cut.width) * BytesPerPixel;
  cut.pixels.resize(rowBytes * cut.height);
  for (std::uint32_t y = 0; y < cut.height; ++y) {
    const std::size_t from = ((static_cast<std::size_t>((rect.y * scale) + y) * sheet.width) +
                              (static_cast<std::size_t>(rect.x) * scale)) *
                             BytesPerPixel;
    std::copy_n(sheet.pixels.begin() + static_cast<std::ptrdiff_t>(from), rowBytes,
                cut.pixels.begin() + static_cast<std::ptrdiff_t>(y * rowBytes));
  }
  return cut;
}

std::optional<TouchIconSet> cutSheet(render::Renderer& renderer,
                                     const assets::VirtualFileSystem& files,
                                     const TouchIconSheet& sheet, const TouchIconSet& base) {
  const auto asset = assets::AssetId::parse(sheet.asset);
  if (!asset) {
    return std::nullopt;
  }
  TouchIconSet icons = base;
  std::map<std::optional<std::size_t>, assets::Image> pictures;
  for (const TouchIconCut& cut : sheet.cuts) {
    auto picture = pictures.find(cut.palette);
    if (picture == pictures.end()) {
      auto loaded =
          ui::loadImage(files, ui::ImageReference{.asset = *asset, .palette = cut.palette});
      if (!loaded) {
        return std::nullopt;
      }
      picture = pictures.emplace(cut.palette, std::move(*loaded)).first;
    }
    const auto pixels = cutOut(picture->second, sheet.width, cut.rect);
    if (!pixels) {
      return std::nullopt;
    }
    const auto texture = textureOf(renderer, *pixels);
    if (!texture) {
      return std::nullopt;
    }
    icons.at(std::to_underlying(cut.icon)) = *texture;
  }
  return icons;
}

} // namespace

std::optional<TouchIconCatalog> loadTouchIcons(render::Renderer& renderer,
                                               const assets::VirtualFileSystem& files) {
  const std::optional<TouchIconSet> base = loadConcept(renderer, files);
  if (!base) {
    return std::nullopt;
  }
  TouchIconCatalog::SkinIcons skins;
  for (const TouchIconSheet& sheet : icon_sheets::Sheets) {
    if (auto icons = cutSheet(renderer, files, sheet, *base)) {
      skins.emplace(sheet.skin, *icons);
    } else if (sheet.warnsWhenMissing) {
      core::logWarning("{}", messages::TouchOriginalIconsMissing);
    }
  }
  return TouchIconCatalog{*base, std::move(skins)};
}

} // namespace dwe::app::touch
