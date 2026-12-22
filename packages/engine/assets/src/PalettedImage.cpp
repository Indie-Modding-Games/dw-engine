#include <AssetsImagePalettes.hpp>
#include <AssetsPngOnlyImages.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <PackManifest.hpp>
#include <PalettedImage.hpp>

#include <expected>
#include <format>
#include <utility>

#include "messages.hpp"

namespace dwe::assets {

namespace {

// A mod's own images load as they are: its author cannot add to PngOnlyImages.
bool isModImage(const VirtualFileSystem& files, const AssetId& id) {
  const AssetSource* source = files.resolve(id);
  return source != nullptr && files.packOf(*source).manifest.layer >= Layer::Mods;
}

core::Result<void> checkIndicesKept(const VirtualFileSystem& files, const AssetId& id,
                                    const std::string& meta) {
  if (pngReadingOf(id, nullptr) == PngReading::Indexed || isModImage(files, id)) {
    return {};
  }
  const auto root = core::parseYaml(meta);
  if (!root) {
    return std::unexpected{root.error()};
  }
  return paletteChosenAtRuntime(*root)
             ? core::Result<void>{}
             : core::fail(core::formatMessage(messages::UndeclaredPngImage, id.str()));
}

} // namespace

core::Result<PalettedImage> readPalettedImage(const VirtualFileSystem& files, const AssetId& id) {
  const auto png = files.read(id);
  if (!png) {
    return std::unexpected{png.error()};
  }
  return decodePalettedImage(files, id, *png);
}

core::Result<PalettedImage> decodePalettedImage(const VirtualFileSystem& files, const AssetId& id,
                                                std::span<const std::byte> png) {
  const auto metaId = AssetId::parse(std::format("{}{}", id.str(), ImageMetaSuffix));
  if (!metaId) {
    return std::unexpected{metaId.error()};
  }
  const auto metaBytes = files.read(*metaId);
  if (!metaBytes) {
    return std::unexpected{metaBytes.error()};
  }
  std::string meta{reinterpret_cast<const char*>(metaBytes->data()), metaBytes->size()};
  if (auto kept = checkIndicesKept(files, id, meta); !kept) {
    return std::unexpected{kept.error()};
  }
  auto indexed = decodeIndexedPng(png);
  if (!indexed) {
    return std::unexpected{indexed.error()};
  }
  auto palettes = parseImagePalettes(meta);
  if (!palettes) {
    return std::unexpected{palettes.error()};
  }
  return PalettedImage{
      .indexed = std::move(*indexed), .meta = std::move(meta), .palettes = std::move(*palettes)};
}

} // namespace dwe::assets
