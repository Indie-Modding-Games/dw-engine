#include "field/battle/EffectSheets.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/image_palettes.hpp>
#include <dwe/assets/indexed_image.hpp>
#include <dwe/assets/map_images.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "field/scene/FieldCore.hpp"
#include "field/scene/TextureImages.hpp"

namespace dwe::app {

namespace {

using game::battle::EffectPaletteRow;
using game::battle::EffectPalettes;
// efe.c: renderEFEFlash: SPOT256 (8-bit, at 832, 384, CLUT row 487) in the page at 832, 256; its
// 64 x 64 quarter at u and v 0xC0 of the page (row 64 of the sheet), corner at the centre.
constexpr std::string_view LightSheet = "texture/etcdat/spot256";
constexpr std::int32_t FlashQuarter = 64;
constexpr std::int32_t FlashRow = 64;
constexpr std::size_t PixelBytes = 4;
} // namespace

// A paletted image of the content with a row of its CLUT (its _meta palettes), its colours with
// STP at SemiTransparentAlpha so a semi-transparent sprite mixes them (colorFromOriginal).
core::Result<PalettedSheet> readPalettedSheet(const assets::VirtualFileSystem& files,
                                              std::string_view image, std::int32_t palette) {
  auto png = assets::AssetId::parse(image);
  auto meta = assets::AssetId::parse(std::format("{}{}", image, assets::ImageMetaSuffix));
  if (!png || !meta) {
    return std::unexpected{!png ? png.error() : meta.error()};
  }
  auto pngBytes = files.read(*png);
  auto metaBytes = files.read(*meta);
  if (!pngBytes || !metaBytes) {
    return std::unexpected{!pngBytes ? pngBytes.error() : metaBytes.error()};
  }
  auto indexed = assets::decodeIndexedPng(*pngBytes);
  if (!indexed) {
    return std::unexpected{indexed.error()};
  }
  std::string metaText{reinterpret_cast<const char*>(metaBytes->data()), metaBytes->size()};
  auto palettes = assets::parseImagePalettes(metaText);
  if (!palettes) {
    return std::unexpected{palettes.error()};
  }
  if (palette < 0 || std::cmp_greater_equal(palette, palettes->size())) {
    return core::fail(std::format("no palette {} of {}", palette, palettes->size()));
  }
  return PalettedSheet{.indexed = std::move(*indexed),
                       .meta = std::move(metaText),
                       .palette = std::move(palettes->at(static_cast<std::size_t>(palette)))};
}

// A paletted image of the content with a row of its CLUT (its _meta palettes), its colours with
// STP at SemiTransparentAlpha so a semi-transparent sprite mixes them (colorFromOriginal).
core::Result<assets::Image> effectSheetImage(const assets::VirtualFileSystem& files,
                                             const std::string& image, std::int32_t palette,
                                             const EffectPaletteRow* rewritten) {
  auto sheet = readPalettedSheet(files, image, palette);
  if (!sheet) {
    return std::unexpected{sheet.error()};
  }
  std::vector<assets::PaletteColor> colors;
  for (const std::uint16_t color : sheet->palette) {
    const std::size_t index = colors.size();
    const bool written = rewritten != nullptr && index < rewritten->colors.size() &&
                         rewritten->colors.at(index).has_value();
    colors.push_back(assets::colorFromOriginal(written ? *rewritten->colors.at(index) : color));
  }
  return assets::applyPalette(sheet->indexed, colors);
}

const EffectPaletteRow* rewrittenRow(const EffectPalettes& palettes, std::int32_t palette) {
  const auto found = palettes.find(palette);
  return found != palettes.end() ? &found->second : nullptr;
}

std::optional<std::size_t> EffectSheets::effectTexture(const std::string& move,
                                                       std::int32_t palette,
                                                       const EffectPalettes& palettes) {
  return sheetTexture(std::format("effect/{}/texture", move), palette,
                      rewrittenRow(palettes, palette));
}

std::optional<std::size_t> EffectSheets::sheetTexture(const std::string& name, std::int32_t palette,
                                                      const EffectPaletteRow* rewritten) {
  const auto key =
      std::tuple{name, palette, rewritten != nullptr ? std::optional{*rewritten} : std::nullopt};
  if (const auto found = effectTextures_.find(key); found != effectTextures_.end()) {
    return found->second;
  }
  const auto added =
      addBillboard(*core_.mapRenderer, effectSheetImage(*core_.files, name, palette, rewritten));
  const std::optional<std::size_t> texture = added ? std::optional{*added} : std::nullopt;
  if (!added) {
    core::logWarning("battle: no effect texture {} (palette {}): {}", name, palette,
                     added.error().message);
  }
  effectTextures_.emplace(key, texture);
  return texture;
}

std::optional<std::size_t> EffectSheets::plainTexture() {
  if (!plainTexture_) {
    constexpr auto White = std::byte{0xFF};
    const assets::Image white{.width = 1, .height = 1, .pixels = {White, White, White, White}};
    auto added = core_.mapRenderer->addBillboardTexture(white);
    if (!added) {
      core::logWarning("battle: no texture for the effects' lines: {}", added.error().message);
    }
    plainTexture_ = added ? std::optional{*added} : std::nullopt;
  }
  return *plainTexture_;
}

std::optional<std::size_t> EffectSheets::flashTexture(std::int32_t u) {
  if (const auto found = flashTextures_.find(u); found != flashTextures_.end()) {
    return found->second;
  }
  std::optional<std::size_t> texture;
  auto sheet = effectSheetImage(*core_.files, std::string{LightSheet}, 0, nullptr);
  if (sheet && (std::cmp_less(sheet->width, u + FlashQuarter) ||
                std::cmp_less(sheet->height, FlashRow + FlashQuarter))) {
    sheet = core::fail(std::format("{} x {} texels, too small", sheet->width, sheet->height));
  }
  if (sheet) {
    // renderParticleFlash draws the quarter four times, mirrored so its corner meets the centre.
    constexpr std::int32_t Side = 2 * FlashQuarter;
    assets::Image glow{.width = Side, .height = Side, .pixels = {}};
    glow.pixels.resize(static_cast<std::size_t>(Side) * Side * PixelBytes);
    for (std::int32_t y = 0; y < Side; ++y) {
      for (std::int32_t x = 0; x < Side; ++x) {
        const std::int32_t qx = x < FlashQuarter ? x : Side - 1 - x;
        const std::int32_t qy = y < FlashQuarter ? y : Side - 1 - y;
        const auto from = ((static_cast<std::size_t>(FlashRow + qy) * sheet->width) +
                           static_cast<std::size_t>(u + qx)) *
                          PixelBytes;
        const auto to =
            ((static_cast<std::size_t>(y) * Side) + static_cast<std::size_t>(x)) * PixelBytes;
        std::copy_n(sheet->pixels.begin() + static_cast<std::ptrdiff_t>(from), PixelBytes,
                    glow.pixels.begin() + static_cast<std::ptrdiff_t>(to));
      }
    }
    if (auto added = core_.mapRenderer->addBillboardTexture(glow)) {
      texture = *added;
    } else {
      sheet = std::unexpected{added.error()};
    }
  }
  if (!sheet) {
    core::logWarning("battle: no texture for the effects' flashes: {}", sheet.error().message);
  }
  flashTextures_.emplace(u, texture);
  return texture;
}

} // namespace dwe::app
