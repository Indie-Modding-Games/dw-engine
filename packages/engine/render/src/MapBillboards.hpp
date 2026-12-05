#pragma once

#include <AssetsImage.hpp>
#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <MapImages.hpp>
#include <Renderer.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

// An upright, camera-facing marker standing on a world point, drawn with depth like a model: for
// debugging the camera and the depth layers before the models exist.
struct MapMarker {
  glm::vec3 feet{0.0F};
  float width = 60.0F;
  float height = 160.0F;
  glm::vec4 color{1.0F, 0.2F, 0.6F, 1.0F};
};

// A textured quad in the world, drawn with depth after the markers and before the depth layers:
// upright and facing the camera, centred on its point, as the original's items on the ground
// (item.c: renderOverworldItem), or flat on the ground around it, as their shadows
// (renderDroppedItemShadow).
struct MapBillboard {
  glm::vec3 centre{0.0F};
  // World units: the width and height of an upright one, the x and z sides of a flat one.
  glm::vec2 size{0.0F};
  bool flat = false;
  // A texture of MapBillboards::addTexture, and the rectangle of it drawn, in texels.
  std::size_t texture = 0;
  glm::vec2 texel{0.0F};
  glm::vec2 texels{0.0F};
  // A semi-transparent one mixes its texels with STP with this blend and draws the others opaque,
  // as the depth-layer sprites.
  assets::SpriteBlend blend = assets::SpriteBlend::Opaque;
  // Multiplies the texels' colours: the original's 0x80 is 1.
  glm::vec3 color{1.0F};
  // An upright one's point on the centre, as fractions of its size from its top-left corner, and
  // its turn on screen around it, clockwise in radians (GsSPRITE mx, my and rotate). A flat one
  // turns about the world's up instead: its x side runs along (cos turn, 0, sin turn).
  glm::vec2 pivot{0.5F};
  float turn = 0.0F;
  // An upright card that does not face the camera: the unit world direction its texels run along
  // (left to right), standing on the world's up. A flat one ignores it.
  std::optional<glm::vec3> card = std::nullopt;
};

// A texture billboards are drawn with, and its size in texels.
struct BillboardTexture {
  TextureId id;
  glm::vec2 size{0.0F};
};

// What a field map draws in the world besides its scenery: the markers and billboards drawn with
// the depth layers, over the models, and the billboards on the ground, under them.
class MapBillboards {
public:
  explicit MapBillboards(Renderer& renderer) : renderer_(&renderer) {}

  // Uploads a texture for billboards: RGBA whose alpha is 0 (not drawn), 128 (STP) or 255. It
  // stays across maps until release(). Returns its index for MapBillboard::texture.
  core::Result<std::size_t> addTexture(const assets::Image& image);
  void release();
  [[nodiscard]] const BillboardTexture* texture(std::size_t index) const {
    return index < textures_.size() ? &textures_[index] : nullptr;
  }

  // Markers drawn by the layer drawer before the depth layers, so the layers cover them as they
  // cover models.
  void setMarkers(std::span<const MapMarker> markers) {
    markers_.assign(markers.begin(), markers.end());
  }
  [[nodiscard]] std::span<const MapMarker> markers() const { return markers_; }

  // Billboards drawn by the layer drawer after the markers, in this order, until replaced.
  void set(std::span<const MapBillboard> billboards) {
    items_.assign(billboards.begin(), billboards.end());
  }
  [[nodiscard]] std::span<const MapBillboard> items() const { return items_; }

  // Billboards drawn by the ground drawer right after the background, before the models, in this
  // order, until replaced: what lies on the ground under everything, as the characters' shadows
  // the original sorts behind everything (drop_shadow.c: renderDropShadow, ordering table 0xFFD).
  // The models cover them, the depth layers too; not drawn with a stage camera.
  void setGround(std::span<const MapBillboard> billboards) {
    ground_.assign(billboards.begin(), billboards.end());
  }
  [[nodiscard]] std::span<const MapBillboard> ground() const { return ground_; }

private:
  Renderer* renderer_;
  std::vector<BillboardTexture> textures_;
  std::vector<MapMarker> markers_;
  std::vector<MapBillboard> items_;
  std::vector<MapBillboard> ground_;
};

} // namespace dwe::render
