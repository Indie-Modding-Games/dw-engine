#include <AssetsImagePalettes.hpp>
#include <CoreYaml.hpp>
#include <MapImages.hpp>

#include <charconv>
#include <cstdint>
#include <format>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "messages.hpp"

namespace dwe::assets {

namespace {

core::Result<std::int32_t> readInt(const core::YamlNode& node, std::string_view key) {
  const core::YamlNode* value = node.find(key);
  if (value == nullptr || !value->isScalar()) {
    return core::fail(std::format("texture metadata: '{}' is missing", key));
  }
  std::int32_t number = 0;
  const std::string& text = value->text();
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return core::fail(std::format("texture metadata: '{}' is not a number", key));
  }
  return number;
}

core::Result<std::vector<PaletteColor>> readClut(const core::YamlNode& node) {
  if (!node.isScalar()) {
    return core::fail(std::string{messages::PaletteNotText});
  }
  auto values = parseOriginalPalette(node.text());
  if (!values) {
    return std::unexpected{values.error()};
  }
  std::vector<PaletteColor> colors;
  colors.reserve(values->size());
  for (const std::uint16_t value : *values) {
    colors.push_back(colorFromOriginal(value));
  }
  return colors;
}

} // namespace

PaletteColor colorFromOriginal(std::uint16_t value) {
  if (value == 0) {
    return {};
  }
  const auto channel = [value](int shift) {
    const auto bits = static_cast<std::uint8_t>((value >> shift) & 0x1F);
    return static_cast<std::uint8_t>((bits << 3) | (bits >> 2));
  };
  constexpr std::uint16_t SemiTransparencyBit = 0x8000;
  const std::uint8_t alpha = (value & SemiTransparencyBit) != 0 ? SemiTransparentAlpha : 255;
  return {.red = channel(0), .green = channel(5), .blue = channel(10), .alpha = alpha};
}

std::vector<PaletteColor> paletteFromPng(std::vector<PaletteColor> palette) {
  constexpr PaletteColor OpaqueBlack{.red = 0, .green = 0, .blue = 0, .alpha = 255};
  for (PaletteColor& color : palette) {
    if (color == OpaqueBlack) {
      color.alpha = SemiTransparentAlpha;
    }
  }
  return palette;
}

core::Result<MapTexturePage> parseMapTexturePage(std::int32_t bitsPerPixel, IndexedImage image,
                                                 std::string_view metaYaml) {
  auto root = core::parseYaml(metaYaml);
  if (!root) {
    return std::unexpected{root.error()};
  }
  const core::YamlNode* imageRect = root->find("image_rect");
  const core::YamlNode* clutRect = root->find("clut_rect");
  const core::YamlNode* palettes = root->find("palettes");
  if (imageRect == nullptr || clutRect == nullptr || palettes == nullptr ||
      !palettes->isSequence()) {
    return core::fail("texture metadata: image_rect, clut_rect or palettes is missing");
  }
  auto vramX = readInt(*imageRect, "x");
  auto vramY = readInt(*imageRect, "y");
  auto clutRow = readInt(*clutRect, "y");
  for (const auto* value : {&vramX, &vramY, &clutRow}) {
    if (!*value) {
      return std::unexpected{value->error()};
    }
  }
  MapTexturePage page{
      .bitsPerPixel = bitsPerPixel,
      .vramX = *vramX,
      .vramY = *vramY,
      .clutRow = *clutRow,
      .image = std::move(image),
      .cluts = {},
  };
  for (const core::YamlNode& palette : palettes->items()) {
    auto colors = readClut(palette);
    if (!colors) {
      return std::unexpected{colors.error()};
    }
    page.cluts.push_back(std::move(*colors));
  }
  return page;
}

} // namespace dwe::assets
