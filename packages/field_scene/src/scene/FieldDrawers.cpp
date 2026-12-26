#include "scene/FieldDrawers.hpp"

#include <MapCamera.hpp>
#include <MapRenderer.hpp>
#include <ModelRenderer.hpp>
#include <RenderCamera.hpp>
#include <ScenePrims.hpp>

#include <optional>
#include <span>

#include "scene/FieldCore.hpp"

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
  // The front planes of a map in layers and the weather over the map and its characters, under the
  // screen primitives (the mist, the effects' flashes, the story's fades) and the interface.
  drawers_ = {
      &map.backgroundDrawer(), &map.groundDrawer(),   &cameraSync_,          &models.opaque(),
      &map.layerDrawer(),      &models.translucent(), &map.frontDrawer(),    &weather,
      core_.mistDrawer.get(),  &models.again(),       core_.primDrawer.get()};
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
  return core_.mapRenderer->scenery().scene();
}

} // namespace dwe::app
