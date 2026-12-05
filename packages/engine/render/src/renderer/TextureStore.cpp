#include <renderer/TextureStore.hpp>

#include <format>
#include <utility>

namespace dwe::render {

core::Result<rhi::TextureId> TextureStore::add(rhi::Image image) {
  auto texture = bindless_->add(image);
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  if (texture->index >= textures_.size()) {
    textures_.resize(std::size_t{texture->index} + 1);
  }
  textures_[texture->index] = std::move(image);
  return *texture;
}

void TextureStore::replace(rhi::TextureId texture, rhi::Image image) {
  bindless_->replace(texture, image);
  textures_[texture.index] = std::move(image);
}

void TextureStore::remove(rhi::TextureId texture) {
  bindless_->remove(texture);
  textures_[texture.index].reset();
}

core::Result<void> TextureStore::write(rhi::TextureId texture, const rhi::Rect& region,
                                       std::span<const std::byte> pixels) {
  if (find(texture) == nullptr) {
    return core::fail(std::format("there is no texture {}", texture.index));
  }
  return textures_[texture.index]->write(region, pixels);
}

const rhi::Image* TextureStore::find(rhi::TextureId texture) const {
  if (!bindless_->contains(texture) || texture.index >= textures_.size()) {
    return nullptr;
  }
  const std::optional<rhi::Image>& image = textures_[texture.index];
  return image ? &*image : nullptr;
}

} // namespace dwe::render
