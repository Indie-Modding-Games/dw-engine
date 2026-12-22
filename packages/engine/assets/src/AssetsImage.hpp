#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dwe::assets {

// An image with 8-bit RGBA pixels, row by row from the top left: width * height * 4 bytes.
struct Image {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::vector<std::byte> pixels;
};

// The longest side decodePng accepts: no GPU takes a larger texture, and a forged header cannot ask
// for gigabytes.
inline constexpr std::uint32_t MaxImageSide = 16384;

// What the header of a PNG says, read without decoding its pixels.
struct PngHeader {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  // Colour type 3: each pixel is an index into the PNG's palette.
  bool indexed = false;
};

// Reads the header of a PNG. Fails if the bytes do not start with a valid one.
core::Result<PngHeader> inspectPng(std::span<const std::byte> png);

// Fails when a PNG is larger than MaxImageSide on a side.
core::Result<void> checkPngSide(const PngHeader& header);

// Decodes a PNG of any colour type and bit depth to 8-bit RGBA.
core::Result<Image> decodePng(std::span<const std::byte> png);
// The same for the game's own image `id` whose exact pixels matter: fails when PngOnlyImages does
// not declare it so, since dwx cook would turn it into a lossy texture.
core::Result<Image> decodeExactPng(const AssetId& id, std::span<const std::byte> png);

// Encodes an image as an 8-bit RGBA PNG, for screenshots and tools. Fails when the pixels do not
// match the size.
core::Result<std::vector<std::byte>> encodePng(const Image& image);

} // namespace dwe::assets
