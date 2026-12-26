#pragma once

#include <AssetsImage.hpp>
#include <CoreError.hpp>

#include <cstddef>
#include <cstdint>
#include <span>

namespace dwe::assets {

// The most pixels decodeWebp accepts: an 8192x8192 picture, 256 MiB once decoded.
inline constexpr std::uint64_t MaxWebpPixels = std::uint64_t{1} << 26;

// What the header of a WebP says, read without decoding its pixels.
struct WebpHeader {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  bool alpha = false;
};

// Whether the bytes start as a WebP file does, whatever comes after.
bool isWebp(std::span<const std::byte> bytes);

// Reads the header of a still WebP picture and checks that the file is whole and its size within
// MaxImageSide and MaxWebpPixels.
core::Result<WebpHeader> inspectWebp(std::span<const std::byte> webp);

// Decodes a still WebP picture to 8-bit RGBA. Nothing is reserved before inspectWebp accepts it.
core::Result<Image> decodeWebp(std::span<const std::byte> webp);

// Decodes a picture in either format, told apart by its first bytes.
core::Result<Image> decodePicture(std::span<const std::byte> bytes);

} // namespace dwe::assets
