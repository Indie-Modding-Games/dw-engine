#include <CoreLog.hpp>

#include <map/MapTexels.hpp>

#include <algorithm>

namespace dwe::render {

std::vector<assets::PaletteColor> paletteRow(std::span<const assets::PaletteColor> palette) {
  std::vector<assets::PaletteColor> row(PaletteColors);
  std::copy_n(palette.begin(), std::min<std::size_t>(palette.size(), PaletteColors), row.begin());
  return row;
}

std::vector<std::byte> indexTexels(std::span<const std::uint8_t> indices) {
  std::vector<std::byte> texels(indices.size() * 4);
  for (std::size_t index = 0; index < indices.size(); ++index) {
    texels[index * 4] = std::byte{indices[index]};
    texels[(index * 4) + 3] = std::byte{255};
  }
  return texels;
}

core::Result<TextureId> makeMapTexture(Renderer& renderer, rhi::Extent extent,
                                       std::span<const std::byte> pixels) {
  auto texture = renderer.queueTexture(extent, pixels);
  if (texture) {
    return texture;
  }
  core::logWarning("map: cannot queue a {}x{} texture ({}); uploading it at once", extent.width,
                   extent.height, texture.error().message);
  return renderer.createTexture(extent, pixels);
}

bool rewriteMapTexture(Renderer& renderer, TextureId texture, rhi::Extent extent,
                       std::span<const std::byte> texels) {
  const auto written = renderer.queueTextureUpdate(
      texture, {.x = 0, .y = 0, .width = extent.width, .height = extent.height}, texels);
  if (!written) {
    core::logWarning("map: cannot update a texture: {}", written.error().message);
    return false;
  }
  return true;
}

} // namespace dwe::render
