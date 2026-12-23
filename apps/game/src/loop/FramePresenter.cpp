#include "loop/FramePresenter.hpp"

#include <FieldParts.hpp>
#include <GraphicsOptions.hpp>

#include <array>
#include <functional>

#include "debug/MapOverlay.hpp"
#include "flow/MovieFlow.hpp"
#include "flow/NewGameFlow.hpp"
#include "loop/FrameClock.hpp"
#include "net/VersusLink.hpp"
#include "platform/PlatformShell.hpp"
#include "platform/TouchControls.hpp"
#include "present/MenuFigures.hpp"

namespace dwe::app {

bool FramePresenter::present(bool loading) {
  overlayStats_ = {
      .framesPerSecond = deps_.clock.fps().framesPerSecond,
      .frameMilliseconds = state_.frameSeconds * 1000.0,
      .ticksThisFrame = state_.ticks,
  };
  // The fade goes over the scene and under the UI: the HUD fades its panels itself and keeps the
  // map's name on top, as the original draws it in front of the fade (map.c: renderMapName).
  const std::array<render::Drawer*, 1> uiDrawers{&deps_.figures.fade()};
  const bool showingMovie = deps_.movies.playing();
  const GraphicsOptions& graphics = deps_.graphics.options();
  render::Renderer& renderer = deps_.shell.renderer();
  renderer.setMultisampling(graphics.antialiasing);
  filterTextures();
  const SceneDrawers drawers = sceneDrawers(showingMovie);
  const std::vector<render::TextureScene> scenes = textureScenes(showingMovie, loading);
  deps_.overlay.draw(deps_.flow.playing(), showingMovie, deps_.shell.debugUi());
  const auto drawOverlay = [this](const rhi::Frame& frame) {
    deps_.shell.debugUi().draw(frame, overlayStats_, deps_.input, deps_.scripts,
                               {.x = 0.0F, .y = 0.0F, .radius = 0.0F});
  };
  return renderer.renderFrame({
      .clearColor = {0.0F, 0.0F, 0.0F, 1.0F},
      .scene = drawers.scene,
      .ui = showingMovie ? std::span<render::Drawer* const>{} : uiDrawers,
      .overlay = std::ref(drawOverlay),
      .textureScenes = scenes,
      .post = drawers.post,
      .region = deps_.touch.dsPanel.gameRegion(),
      .screen = deps_.touch.hud.screenLayers(deps_.shell.uiRenderer(), showingMovie),
      .sceneScale =
          showingMovie || drawers.full ? 1.0F : static_cast<float>(graphics.renderScale) / 100.0F,
  });
}

void FramePresenter::filterTextures() {
  // The models' texture filter for the menus' figures and the new game's host (the field's own
  // takes it in setGraphics); each uploads its textures again only when the filter changes.
  std::vector<render::ModelRenderer*> figures = deps_.figures.models();
  if (NewGameInterview* interview = deps_.newGame.interview()) {
    figures.push_back(&interview->models());
  }
  for (render::ModelRenderer* figure : figures) {
    applyTextureFilter(*figure, deps_.graphics.options());
  }
}

FramePresenter::SceneDrawers FramePresenter::sceneDrawers(bool showingMovie) {
  const GraphicsOptions& graphics = deps_.graphics.options();
  if (showingMovie) {
    MovieScreen& movie = *deps_.movies.screen();
    movieDrawers_ = {&movie.picture().drawer()};
    // The texture filter «upscaled» upscales the movie too, with a sharpen pass after it.
    movie.picture().setUpscaled(graphics.textureFilter == TextureFilter::Upscaled);
    return {.scene = movieDrawers_, .post = movie.picture().postDrawer()};
  }
  if (PlaySession* play = deps_.flow.playing()) {
    if (const auto map = play->mapDrawers(); !map.empty()) {
      return {.scene = map, .full = true};
    }
    FieldFeature& field = play->scene();
    field.parts().look.graphics.setGraphics(graphics);
    return {.scene = field.parts().view.drawers.drawers(),
            .post = field.parts().look.graphics.postDrawer()};
  }
  if (NewGameInterview* interview = deps_.newGame.interview()) {
    return {.scene = interview->drawers()};
  }
  if (FieldFeature* arena = deps_.versus.screen().arenaScene()) {
    return {.scene = arena->parts().view.drawers.drawers(),
            .post = arena->parts().look.graphics.postDrawer()};
  }
  return {};
}

std::vector<render::TextureScene> FramePresenter::textureScenes(bool showingMovie, bool loading) {
  std::vector<render::TextureScene> scenes;
  PlaySession* play = deps_.flow.playing();
  if (!showingMovie && play != nullptr) {
    // HD scenery's background pass: what the scroll uncovered, before the scene pass reads it.
    if (const auto hdPass = play->scene().parts().view.drawers.hdSceneryScene()) {
      scenes.push_back(*hdPass);
    }
    deps_.figures.followPartner(*play, deps_.files, deps_.platform);
  }
  deps_.figures.addScenes({.play = play,
                           .showingMovie = showingMovie,
                           .loading = loading,
                           .seconds = state_.frameSeconds},
                          deps_.ui, scenes);
  return scenes;
}

} // namespace dwe::app
