#include "Quantizer.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <utility>

namespace dwe::signs::painter {

Quantizer::Quantizer(std::span<const assets::PaletteColor> palette,
                     std::vector<std::uint8_t> allowed)
    : palette_(palette), allowed_(std::move(allowed)) {}

std::uint8_t Quantizer::nearest(const Color& color) {
  const auto key = (static_cast<std::uint32_t>(std::clamp(color.red, 0.0F, 255.0F)) << 16U) |
                   (static_cast<std::uint32_t>(std::clamp(color.green, 0.0F, 255.0F)) << 8U) |
                   static_cast<std::uint32_t>(std::clamp(color.blue, 0.0F, 255.0F));
  if (const auto found = cache_.find(key); found != cache_.end()) {
    return found->second;
  }
  std::uint8_t best = allowed_.front();
  float bestDistance = std::numeric_limits<float>::max();
  for (const std::uint8_t index : allowed_) {
    const Color candidate = colorOf(palette_[index]);
    const float red = candidate.red - color.red;
    const float green = candidate.green - color.green;
    const float blue = candidate.blue - color.blue;
    const float distance = (2.0F * red * red) + (4.0F * green * green) + (3.0F * blue * blue);
    if (distance < bestDistance) {
      bestDistance = distance;
      best = index;
    }
  }
  cache_.emplace(key, best);
  return best;
}

std::vector<std::uint8_t> allowedIndices(const assets::IndexedImage& image,
                                         std::span<const assets::PaletteColor> palette,
                                         const PixelRect& around, SignColors colors) {
  const std::size_t count = std::min<std::size_t>(palette.size(), 256);
  std::vector<bool> present(count, false);
  const PixelRect ring = intersect({.x = around.x - 1,
                                    .y = around.y - 1,
                                    .width = around.width + 2,
                                    .height = around.height + 2},
                                   boundsOf(image));
  forEachPixel(ring, [&](std::int32_t x, std::int32_t y) {
    const std::uint8_t index = indexAt(image, x, y);
    if (index < count) {
      present[index] = true;
    }
  });
  std::vector<std::uint8_t> allowed;
  for (std::size_t index = 0; index < count; ++index) {
    const std::uint8_t alpha = palette[index].alpha;
    const bool keep = colors == SignColors::Region ? present[index] && alpha != 0
                                                   : alpha == 255 || (present[index] && alpha != 0);
    if (keep) {
      allowed.push_back(static_cast<std::uint8_t>(index));
    }
  }
  return allowed;
}

} // namespace dwe::signs::painter
