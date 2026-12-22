#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <IndexedImage.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace dwe::assets {

// The only way the game reads an image by its palette indices; decodeExactPng (AssetsImage.hpp) is
// the one for exact pixels. Both refuse an id that dwx cook would turn into a texture, so an image
// missing in PngOnlyImages fails with loose files too and not only in an installed game.

// An indexed image with the text of its metadata and the palettes it lists, in the original's
// colours.
struct PalettedImage {
  IndexedImage indexed;
  std::string meta;
  std::vector<std::vector<std::uint16_t>> palettes;
};

core::Result<PalettedImage> readPalettedImage(const VirtualFileSystem& files, const AssetId& id);
// The same for a caller that has already read the image's file.
core::Result<PalettedImage> decodePalettedImage(const VirtualFileSystem& files, const AssetId& id,
                                                std::span<const std::byte> png);

} // namespace dwe::assets
