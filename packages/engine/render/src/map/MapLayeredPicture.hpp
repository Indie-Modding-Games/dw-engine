#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapLayerImages.hpp>
#include <MapLiving.hpp>
#include <RenderDrawer.hpp>
#include <Renderer.hpp>

#include <map/MapHdSampling.hpp>
#include <map/MapLayeredPipelines.hpp>
#include <map/MapLayeredPlanes.hpp>
#include <map/MapLayeredPush.hpp>
#include <map/MapLayeredQuads.hpp>
#include <map/MapLayeredScene.hpp>

#include <span>
#include <string_view>
#include <utility>

namespace dwe::render {

// A map's finished picture in layers (assets::MapLayers): the ground, which HD scenery's target
// holds in place of the background, and what is drawn over the characters.
class MapLayeredPicture {
public:
  // `living` outlives it, gives the pictures that are up already, and takes the waves.
  MapLayeredPicture(Renderer& renderer, MapLayeredPipelines pipelines, MapLiving& living)
      : living_(&living), pipelines_(std::move(pipelines)), scene_(renderer, living) {}

  core::Result<void> load(const assets::MapLayerImages& images, const MapWaterShore& shore,
                          const MapCamera& camera);
  void release() {
    scene_.release();
    living_->facings.hide();
    moved_.flowed = false;
  }

  [[nodiscard]] bool loaded() const { return scene_.loaded; }
  // Other pixels for one of its pictures (MapLayeredTextures::update).
  void updatePicture(std::string_view name, const assets::Image& image) {
    scene_.textures.update(name, image);
  }
  // The light the ground has, as last taken by look().
  [[nodiscard]] const LayeredPush& shown() const { return shown_; }
  // Moves on by `seconds`; `player` is the background pixel the front planes open round. The pieces
  // that stand for a sprite of the map's `objects` show while it does.
  void update(double seconds, glm::vec2 player, const MapLayerInstances& objects,
              const MapCamera& camera);
  // Takes how much of each hour is shown and where the camera is; whether the ground drawn before
  // no longer matches.
  bool look(std::span<const double> hours, const MapCamera& camera);

  // Draws the far planes and the ground into the target; false when there was no room for it.
  bool drawGround(DrawContext& context, std::span<const LayeredRegion> regions);
  // Whether the water lives: it is drawn over the ground every frame, `regions` being all of it.
  [[nodiscard]] bool flowing() const {
    return (scene_.water.loaded() || !scene_.flows.boxes().all().empty() ||
            !scene_.falls.boxes().all().empty() || scene_.current.loaded()) &&
           living_->look.living && living_->look.flow;
  }
  bool drawWater(DrawContext& context, std::span<const LayeredRegion> regions);
  // Draws what covers the characters, and the pieces, after them.
  void drawOver(DrawContext& context, const MapCamera& camera, const MapHdSampling& ground,
                float shade);
  // Draws the front planes and the loose points, over every character.
  void drawFront(DrawContext& context, const MapCamera& camera, float shade);

private:
  // How long the map has moved, and its ground; whether its water lived when last looked at.
  struct Moved {
    double seconds = 0.0;
    double ground = 0.0;
    bool flowed = false;
  };

  MapLiving* living_;
  MapLayeredPipelines pipelines_;
  MapLayeredScene scene_;
  MapLayeredQuads quads_;
  LayeredPush shown_;
  PlaneView view_;
  Moved moved_;
};

} // namespace dwe::render
