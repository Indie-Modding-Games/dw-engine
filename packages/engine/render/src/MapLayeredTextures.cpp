#include <MapLayeredTextures.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

namespace dwe::render {

core::Result<void> MapLayeredTextures::add(const std::string& name, const assets::Image& image) {
  auto texture =
      renderer_->createTexture({.width = image.width, .height = image.height}, image.pixels);
  if (!texture) {
    return std::unexpected{texture.error()};
  }
  textures_.emplace(name, LayeredTexture{.id = *texture,
                                         .size = {static_cast<float>(image.width),
                                                  static_cast<float>(image.height)}});
  return {};
}

core::Result<void> MapLayeredTextures::load(const assets::MapLayerImages& images) {
  for (const auto& [name, image] : images.pictures) {
    if (textures_.contains(name)) {
      continue;
    }
    if (auto added = add(name, image); !added) {
      return added;
    }
  }
  return {};
}

bool MapLayeredTextures::loadNext(const assets::MapLayerImages& images) {
  const auto next = std::ranges::find_if(
      images.pictures, [this](const auto& picture) { return !textures_.contains(picture.first); });
  return next != images.pictures.end() && add(next->first, next->second).has_value();
}

void MapLayeredTextures::take(MapLayeredTextures& other) {
  release();
  textures_.swap(other.textures_);
}

void MapLayeredTextures::release() {
  for (const auto& [name, texture] : textures_) {
    renderer_->destroyTexture(texture.id);
  }
  textures_.clear();
}

LayeredTexture MapLayeredTextures::find(std::string_view name) const {
  const auto found = textures_.find(name);
  return found == textures_.end() ? LayeredTexture{} : found->second;
}

glm::uvec3 MapLayeredTextures::find(const assets::MapHourNames& names) const {
  glm::uvec3 pictures{0};
  for (std::size_t hour = 0; hour < names.size(); ++hour) {
    const std::string& name = names[hour].empty() ? names[assets::DayHour] : names[hour];
    pictures[static_cast<glm::length_t>(hour)] = find(name).id.index;
  }
  return pictures;
}

glm::uvec3 MapLayeredTextures::ground(const assets::MapLayers& layers) const {
  assets::MapHourNames names;
  for (std::size_t hour = 0; hour < names.size(); ++hour) {
    names[hour] = layers.hours[hour] ? layers.hours[hour]->picture : "";
  }
  return find(names);
}

} // namespace dwe::render
