#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <IndexedImage.hpp>
#include <MapCutouts.hpp>
#include <MapImages.hpp>
#include <Renderer.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace dwe::render {

// A texture of the sprite sheet: its id, its size, and, when its texels index the background's
// palettes, those indices (HD scenery resolves them to colours).
struct MapSpriteTexture {
  TextureId id;
  glm::vec2 size{0.0F};
  bool timeOfDayPalette = false;
  std::vector<std::uint8_t> indices;
};

// A field map's images on the GPU: the background's palette indices and the sprite sheet's
// textures, with what the depth layers' sprites and their cut-outs need of them.
class MapContent {
public:
  explicit MapContent(Renderer& renderer) : renderer_(&renderer) {}

  // The textures are uploaded at once, at load time, so the map's first frame already shows them
  // all: queued, a large map's would share the next frame's upload memory with whatever else was
  // queued and could wait a frame.
  core::Result<void> loadBackground(const assets::IndexedImage& background, glm::vec2 size);
  core::Result<void> loadSprites(const assets::MapImages& images);
  // Uploads the background's indices and the sprite textures again from `images`, the map loaded
  // with some pixels changed: false, with a warning, when an upload fails or a texture changed
  // shape.
  bool update(const assets::MapImages& images);
  void release();

  [[nodiscard]] bool loaded() const { return backgroundIndices_.valid(); }
  [[nodiscard]] TextureId backgroundIndices() const { return backgroundIndices_; }
  [[nodiscard]] const assets::IndexedImage& background() const { return background_; }
  // The background's size in pixels (MapCameraDesc::backgroundSize).
  [[nodiscard]] glm::vec2 backgroundSize() const { return backgroundSize_; }
  [[nodiscard]] std::span<const MapSpriteTexture> sprites() const { return sprites_; }
  [[nodiscard]] std::span<const assets::MapSpriteSheet::Placement> placements() const {
    return placements_;
  }
  [[nodiscard]] MapCutouts& cutouts() { return cutouts_; }

private:
  bool updateSprites(const assets::MapImages& images);

  Renderer* renderer_;
  TextureId backgroundIndices_{};
  assets::IndexedImage background_;
  glm::vec2 backgroundSize_{0.0F};
  std::vector<MapSpriteTexture> sprites_;
  std::vector<assets::MapSpriteSheet::Placement> placements_;
  MapCutouts cutouts_;
};

} // namespace dwe::render
