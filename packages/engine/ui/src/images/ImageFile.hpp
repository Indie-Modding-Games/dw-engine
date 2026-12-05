#pragma once

#include <CoreError.hpp>
#include <ImageReference.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dwe::ui {

// An image's file: its bytes and its type, checked against what the reference asks of it.
struct ImageFile {
  std::vector<std::byte> bytes;
  std::string extension;
};

[[nodiscard]] core::Result<ImageFile> readImageFile(const assets::VirtualFileSystem& files,
                                                    const ImageReference& reference);

// The size of an image from its file's header, and the checks that keep a forged header from making
// the UI decode, allocate or inflate more than a UI image needs. A PNG within MaxUiImageSide fits
// MaxUiImageBytes already.
[[nodiscard]] core::Result<ImageSize> headerSize(const ImageReference& reference,
                                                 const ImageFile& file);

// The size of the game's own image: the bottom of the stack, the pack that first gave it.
[[nodiscard]] core::Result<ImageSize> originalSize(const assets::VirtualFileSystem& files,
                                                   const assets::AssetId& image);

// How many of an image's pixels one pixel of the game's own image covers across (1 when the game's
// is the one drawn, or when it cannot be read).
[[nodiscard]] std::uint32_t pixelsPerOriginalPixel(const assets::VirtualFileSystem& files,
                                                   const assets::AssetId& image,
                                                   std::uint32_t width);

} // namespace dwe::ui
