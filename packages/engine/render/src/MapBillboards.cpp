#include <MapBillboards.hpp>

#include <map/MapTexels.hpp>

namespace dwe::render {

core::Result<std::size_t> MapBillboards::addTexture(const assets::Image& image) {
  auto texture = makeMapTexture(*renderer_, {.width = image.width, .height = image.height},
                                std::span{image.pixels});
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  textures_.push_back(
      {.id = *texture,
       .size = {static_cast<float>(image.width), static_cast<float>(image.height)}});
  return textures_.size() - 1;
}

void MapBillboards::release() {
  for (const BillboardTexture& texture : textures_) {
    renderer_->destroyTexture(texture.id);
  }
  textures_.clear();
}

} // namespace dwe::render
