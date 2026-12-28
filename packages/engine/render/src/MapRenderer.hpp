#pragma once

#include <CoreError.hpp>
#include <MapBillboards.hpp>
#include <MapCamera.hpp>
#include <MapColors.hpp>
#include <MapHdScenery.hpp>
#include <MapLiving.hpp>
#include <MapView.hpp>
#include <RenderDrawer.hpp>
#include <RenderMapLayers.hpp>
#include <RenderMapScene.hpp>

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <utility>

namespace dwe::render {

class Renderer;
struct MapParts;

// Draws a field map (docs/formats/maps.md, ADR 0020): the prerendered background of the
// current time of day, then the ground billboards (the characters' shadows), then, after the models
// drawn with camera(), the depth-layer sprites with depth so they cover the models behind them, and
// black bars where the background does not reach. Put backgroundDrawer() first in the scene pass,
// groundDrawer() next, the models after it and layerDrawer() last.
class MapRenderer {
public:
  // The renderer must outlive the map renderer.
  static core::Result<std::unique_ptr<MapRenderer>> create(Renderer& renderer);
  ~MapRenderer();

  // Queues the uploads of a map's background, palettes and sprite textures and sets up its camera
  // and depth layers, showing the palette variant `variant` (MapSceneData::backgroundVariant).
  // Nothing waits for the GPU: call it between frames, and the map draws in the next one. Fails,
  // keeping no map, when the map has no background palette or a texture cannot be made.
  core::Result<void> setMap(const MapSceneData& scene, std::size_t variant);
  // Uploads the background's indices and the sprite textures again from `images`, the map set
  // last with some pixels changed (the signs of another language): sizes and sprite textures must
  // match it. `pictures` are those of a map in layers that changed too, by name. Returns false,
  // with a warning, when an upload of `images` fails.
  bool updateImages(const assets::MapImages& images,
                    std::span<const std::pair<std::string, assets::Image>> pictures = {});
  // Advances the sprite animations by animationSeconds and the palette fade by fadeSeconds (a game
  // may pause one and not the other), and sets the world point the camera centres on. The camera
  // takes the size of the frame's targets when backgroundDrawer() prepares, before the drawers
  // after it.
  void update(double animationSeconds, double fadeSeconds, glm::vec3 worldFocus);
  [[nodiscard]] bool hasMap() const;

  // The map's camera, or a stage's (MapView::camera): the view and projection models must be drawn
  // with. Only valid with a map; sized to the frame being drawn once backgroundDrawer() has
  // prepared it.
  [[nodiscard]] const MapCamera& camera() const;
  [[nodiscard]] MapView& view();
  [[nodiscard]] MapColors& colors();
  [[nodiscard]] MapBillboards& billboards();
  [[nodiscard]] MapHdScenery& scenery();
  [[nodiscard]] MapDepthLayers& layers();
  // What the maps in layers follow; it stays from one map to the next.
  [[nodiscard]] MapLiving& living();

  [[nodiscard]] Drawer& backgroundDrawer();
  [[nodiscard]] Drawer& groundDrawer();
  [[nodiscard]] Drawer& layerDrawer();
  // What a map in layers has in front of everybody: drawn after the translucent models.
  [[nodiscard]] Drawer& frontDrawer();

private:
  explicit MapRenderer(std::unique_ptr<MapParts> parts);
  void releaseMap();

  std::unique_ptr<MapParts> parts_;
};

} // namespace dwe::render
