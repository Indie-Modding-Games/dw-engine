#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <MapLayerImages.hpp>
#include <Renderer.hpp>

#include <map>
#include <string>
#include <string_view>

namespace dwe::render {

// A layer's picture on the GPU, its colours multiplied by its alpha.
struct LayeredTexture {
  TextureId id{};
  // As it was made (MapLayerImages::madeSize).
  glm::vec2 size{0.0F};
};

// The pictures of a map in layers, by name.
class MapLayeredTextures {
public:
  explicit MapLayeredTextures(Renderer& renderer) : renderer_(&renderer) {}

  // Uploads the pictures that are not here yet.
  core::Result<void> load(const assets::MapLayerImages& images);
  // Uploads the first that is not here yet; false when none is left or it could not be made.
  bool loadNext(const assets::MapLayerImages& images);
  // Replaces the pixels of a picture that is here with those of `image`, of the same size.
  void update(std::string_view name, const assets::Image& image);
  // Leaves its own and takes those of `other`.
  void take(MapLayeredTextures& other);
  void release();
  // The picture of this name, or no texture.
  [[nodiscard]] LayeredTexture find(std::string_view name) const;
  // The index of the picture of each hour: the day's for those without one.
  [[nodiscard]] glm::uvec3 find(const assets::MapHourNames& names) const;
  // The index of the ground of each hour.
  [[nodiscard]] glm::uvec3 ground(const assets::MapLayers& layers) const;

private:
  core::Result<void> add(const assets::MapLayerImages& images, const std::string& name);

  Renderer* renderer_;
  std::map<std::string, LayeredTexture, std::less<>> textures_;
};

} // namespace dwe::render
