#include "Patches.hpp"

#include <cstddef>

#include "Canvas.hpp"

namespace dwe::signs::painter {

SignPatch patchOf(const assets::IndexedImage& image, SignTarget::Kind kind,
                  std::int32_t bitsPerPixel, std::int32_t page, const PixelRect& rect) {
  SignPatch patch{
      .kind = kind, .bitsPerPixel = bitsPerPixel, .page = page, .rect = rect, .indices = {}};
  patch.indices.reserve(static_cast<std::size_t>(rect.width) *
                        static_cast<std::size_t>(rect.height));
  forEachPixel(
      rect, [&](std::int32_t x, std::int32_t y) { patch.indices.push_back(indexAt(image, x, y)); });
  return patch;
}

void writePatch(assets::IndexedImage& image, const SignPatch& patch) {
  std::size_t next = 0;
  forEachPixel(patch.rect, [&](std::int32_t x, std::int32_t y) {
    if (inImage(image, x, y) && next < patch.indices.size()) {
      indexAt(image, x, y) = patch.indices[next];
    }
    ++next;
  });
}

} // namespace dwe::signs::painter
