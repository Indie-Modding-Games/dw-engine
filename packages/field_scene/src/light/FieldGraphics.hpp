#pragma once

#include <GraphicsOptions.hpp>
#include <MapHdScenery.hpp>
#include <MapLayersLook.hpp>
#include <MapRenderer.hpp>
#include <MapSwitches.hpp>
#include <RenderDrawer.hpp>
#include <RenderSceneLight.hpp>
#include <SceneGrade.hpp>
#include <VirtualFileSystem.hpp>

#include <memory>
#include <vector>

#include "scene/FieldCore.hpp"

namespace dwe::render {
class WaveArrivals;
} // namespace dwe::render

namespace dwe::app {

struct FieldCore;
struct TimeOfDayLightState;

// field/lights of the game pack (render::parseMapLights); none, with a warning, when it is missing
// or cannot be read: the lights are an option, never a reason not to play.
render::MapLightTable loadMapLights(const assets::VirtualFileSystem& files);

// How the map renderer draws a map with the option: a finished picture is only smoothed, since the
// upscaler reads its fine grain as the original's dithering.
[[nodiscard]] render::MapHdScenery::Quality sceneryQualityOn(SceneryQuality option, bool finished);

struct FieldGraphicsState {
  std::unique_ptr<render::SceneGrade> grade;
  // field/lights, and the lights of the map shown as this frame lights them.
  render::MapLightTable mapLights;
  std::vector<render::BackgroundLight> shownLights;
  // Real seconds for the lights' flicker; nothing in the game reads them.
  double lightSeconds = 0.0;
  // Whether the map shown follows the time of day (palettes per time, no fixed time).
  bool outdoor = false;
};

class FieldGraphics {
public:
  FieldGraphics(FieldCore& core, TimeOfDayLightState& timeOfDayLightState,
                FieldGraphicsState& state)
      : core_(core), timeOfDayLightState_(timeOfDayLightState), state_(state) {}
  // The field's enhanced graphics (apps/docs/architecture/render.md,
  // «Paso de luz y color»): the options the next updates draw with. The sharpness options (scenery
  // quality, the models' texture filter) apply at once.
  void setGraphics(const GraphicsOptions& options);
  [[nodiscard]] const GraphicsOptions& graphics() const { return core_.graphics; }
  // HD scenery (hd_scenery_setting.hpp): the map drawn smooth at the window's resolution, or with
  // the original's pixels. Only the look changes.
  void setHdScenery(bool on) { core_.mapRenderer->scenery().setEnabled(on); }
  // The waves of the map shown as they are drawn, or null where none come in or they stand still.
  [[nodiscard]] const render::WaveArrivals* waves() const;
  // What moves on a map drawn in layers. Only the look changes.
  void setMapLayers(render::MapLayersLook look) { core_.mapRenderer->living().look = look; }
  // The triggers of the story that the map's lamps and pieces follow.
  void setMapSwitches(render::MapSwitches switches) {
    core_.mapRenderer->living().switches = std::move(switches);
  }
  // The pieces of the map that face where the story says.
  [[nodiscard]] render::MapFacings& mapFacings() { return core_.mapRenderer->living().facings; }
  // The light and colour pass for FrameDesc::post: while a map that is not a finished picture
  // (assets::MapImages::finished) is shown and an option wants it, nothing otherwise.
  [[nodiscard]] render::Drawer* postDrawer();
  // The light and colour pass's tint, lights and grade for this frame.
  void gradeScene(double frameSeconds);

private:
  FieldCore& core_;
  TimeOfDayLightState& timeOfDayLightState_;
  FieldGraphicsState& state_;
};

} // namespace dwe::app
