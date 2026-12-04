#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/render/drawer.hpp>
#include <dwe/render/scene_grade.hpp>
#include <dwe/render/scene_light.hpp>

#include <memory>
#include <vector>

#include "core/display/GraphicsOptions.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

struct FieldCore;
struct TimeOfDayLightState;

// field/lights of the game pack (render::parseMapLights); none, with a warning, when it is missing
// or cannot be read: the lights are an option, never a reason not to play.
render::MapLightTable loadMapLights(const assets::VirtualFileSystem& files);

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
  void setHdScenery(bool on) { core_.mapRenderer->setHdScenery(on); }
  // The light and colour pass for FrameDesc::post: while the map is shown and an option wants it,
  // nothing otherwise.
  [[nodiscard]] render::Drawer* postDrawer();
  // The light and colour pass's tint, lights and grade for this frame.
  void gradeScene(double frameSeconds);

private:
  FieldCore& core_;
  TimeOfDayLightState& timeOfDayLightState_;
  FieldGraphicsState& state_;
};

} // namespace dwe::app
