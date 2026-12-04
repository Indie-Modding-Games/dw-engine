#include "field/scene/FieldDrawers.hpp"

#include <dwe/render/camera.hpp>
#include <dwe/render/map_camera.hpp>
#include <dwe/render/map_renderer.hpp>
#include <dwe/render/model_renderer.hpp>

#include <optional>
#include <span>

#include "field/scene/FieldCore.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

void CameraSync::prepare(render::PrepareContext& /*context*/) {
  if (const std::optional<render::Camera>& staged = core_.stage.camera) {
    core_.models->setCamera(
        {.view = staged->view, .projection = staged->projection, .viewport = {}});
    return;
  }
  const render::MapCamera& camera = core_.mapRenderer->camera();
  core_.models->setCamera(
      {.view = camera.view(), .projection = camera.projection(), .viewport = {}});
}

void FieldDrawers::attach(render::Drawer& weather) {
  render::MapRenderer& map = *core_.mapRenderer;
  render::ModelRenderer& models = *core_.models;
  // The weather over the map and its characters, under the screen primitives (the mist, the
  // effects' flashes, the story's fades) and the interface.
  drawers_ = {&map.backgroundDrawer(), &map.groundDrawer(),   &cameraSync_, &models.opaque(),
              &map.layerDrawer(),      &models.translucent(), &weather,     core_.primDrawer.get()};
  stageDrawers_ = {&cameraSync_, &models.opaque(), &models.translucent(), core_.primDrawer.get()};
}

bool FieldDrawers::sceneryOff() const {
  // A stage with a view of its own keeps the map renderer's drawers for the effects.
  return (core_.stage.sceneryHidden && !core_.stage.view) || core_.frame.mapLayerHidden;
}

std::span<render::Drawer* const> FieldDrawers::drawers() {
  return sceneryOff() ? std::span<render::Drawer* const>{stageDrawers_}
                      : std::span<render::Drawer* const>{drawers_};
}

std::optional<render::TextureScene> FieldDrawers::hdSceneryScene() const {
  if (sceneryOff()) {
    return std::nullopt;
  }
  return core_.mapRenderer->hdSceneryScene();
}

} // namespace dwe::app
