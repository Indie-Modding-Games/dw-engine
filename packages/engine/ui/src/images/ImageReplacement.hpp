#pragma once

#include <ImageReference.hpp>
#include <VirtualFileSystem.hpp>

#include <optional>

#include "images/ImageFile.hpp"

namespace dwe::ui {

// A player's image of an image, ready to decode: its reference, its file and the size it is drawn
// at, the original's.
struct Replacement {
  ImageReference reference;
  ImageFile file;
  ImageSize size;
};

// The player's image of the reference's image (assets::paletteImageId), when a pack gives one that
// is usable and of a size the original's scales to; a warning names why one is not.
[[nodiscard]] std::optional<Replacement> findReplacement(const assets::VirtualFileSystem& files,
                                                         const ImageReference& reference);

} // namespace dwe::ui
