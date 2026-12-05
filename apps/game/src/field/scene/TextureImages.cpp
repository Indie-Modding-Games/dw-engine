#include "field/scene/TextureImages.hpp"

#include <MapRenderer.hpp>
#include <Renderer.hpp>

#include <expected>

namespace dwe::app {

void setDrawnAlpha(assets::Image& image, std::byte alpha) {
  constexpr std::size_t Channels = 4;
  for (std::size_t at = Channels - 1; at < image.pixels.size(); at += Channels) {
    if (image.pixels[at] != std::byte{0}) {
      image.pixels[at] = alpha;
    }
  }
}

core::Result<rhi::TextureId> queueImage(render::Renderer& renderer, const assets::Image& image) {
  return renderer.queueTexture({.width = image.width, .height = image.height}, image.pixels);
}

core::Result<std::size_t> addBillboard(render::MapRenderer& map,
                                       const core::Result<assets::Image>& image) {
  if (!image) {
    return std::unexpected{image.error()};
  }
  return map.billboards().addTexture(*image);
}

} // namespace dwe::app
