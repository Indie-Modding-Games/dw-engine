#include "figures/ImageRegion.hpp"

namespace dwe::app {

namespace {

constexpr std::size_t BytesPerTexel = 4;

} // namespace

std::vector<std::byte> imageRegionOf(const assets::Image& image, const rhi::Rect& region) {
  if (region.x < 0 || region.y < 0 ||
      static_cast<std::uint32_t>(region.x) + region.width > image.width ||
      static_cast<std::uint32_t>(region.y) + region.height > image.height) {
    return {};
  }
  std::vector<std::byte> pixels;
  pixels.reserve(std::size_t{region.width} * region.height * BytesPerTexel);
  for (std::uint32_t row = 0; row < region.height; ++row) {
    const std::size_t first = ((static_cast<std::size_t>(region.y) + row) * image.width +
                               static_cast<std::size_t>(region.x)) *
                              BytesPerTexel;
    pixels.insert(pixels.end(), image.pixels.begin() + static_cast<std::ptrdiff_t>(first),
                  image.pixels.begin() + static_cast<std::ptrdiff_t>(
                                             first + std::size_t{region.width} * BytesPerTexel));
  }
  return pixels;
}

} // namespace dwe::app
