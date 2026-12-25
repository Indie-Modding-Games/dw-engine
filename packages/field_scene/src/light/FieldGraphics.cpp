#include "light/FieldGraphics.hpp"

#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <GraphicsOptions.hpp>
#include <MapLiving.hpp>
#include <MapRenderer.hpp>
#include <RenderDrawer.hpp>
#include <RenderSceneLight.hpp>
#include <SceneGrade.hpp>
#include <VirtualFileSystem.hpp>
#include <WaveArrivals.hpp>

#include <cstddef>
#include <string_view>
#include <utility>

#include "light/TimeOfDayLight.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

// The vivid colours' grade: muted colours gain the most, the contrast stays gentle and only the
// brightest spots (lamps, sky, snow) glow.
constexpr float VividVibrance = 0.3F;
constexpr float VividContrast = 0.12F;
constexpr float VividBloom = 0.22F;

} // namespace

render::MapLightTable loadMapLights(const assets::VirtualFileSystem& files) {
  constexpr std::string_view Id = "field/lights";
  auto id = assets::AssetId::parse(Id);
  if (!id || files.resolve(*id) == nullptr) {
    core::logWarning("field: no {}: the maps have no point lights", Id);
    return {};
  }
  auto bytes = files.read(*id);
  if (!bytes) {
    core::logWarning("field: {}: {}", Id, bytes.error().message);
    return {};
  }
  auto table = render::parseMapLights(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  if (!table) {
    core::logWarning("field: {}", table.error().message);
    return {};
  }
  return std::move(*table);
}

render::MapHdScenery::Quality sceneryQualityOn(SceneryQuality option, bool finished) {
  return finished || option == SceneryQuality::Smooth ? render::MapHdScenery::Quality::Smooth
                                                      : render::MapHdScenery::Quality::Upscaled;
}

const render::WaveArrivals* FieldGraphics::waves() const {
  const render::MapLiving& living = core_.mapRenderer->living();
  return living.look.living && living.waves.shown() ? &living.waves : nullptr;
}

void FieldGraphics::setGraphics(const GraphicsOptions& options) {
  core_.graphics = options;
  core_.mapRenderer->scenery().setQuality(
      sceneryQualityOn(options.sceneryQuality, core_.map.images.finished));
  // The fighters and the techniques' models of a battle are the field's too.
  applyTextureFilter(*core_.models, options);
}

render::Drawer* FieldGraphics::postDrawer() {
  const bool wanted = core_.graphics.enhancedLighting || core_.graphics.vividColors;
  const bool mapShown = core_.mapRenderer->hasMap() && !core_.frame.mapLayerHidden &&
                        !(core_.stage.sceneryHidden && !core_.stage.view);
  return wanted && mapShown && !core_.map.images.finished ? state_.grade.get() : nullptr;
}

void FieldGraphics::gradeScene(double frameSeconds) {
  state_.lightSeconds += frameSeconds;
  render::SceneGradeParams params;
  state_.shownLights.clear();
  if (core_.graphics.enhancedLighting && core_.mapRenderer->hasMap()) {
    const float hour = static_cast<float>(timeOfDayLightState_.clock->time().hour) +
                       (static_cast<float>(timeOfDayLightState_.clock->time().minute) / 60.0F);
    const render::DaylightGrade daylight =
        render::daylightAt(hour, timeOfDayLightState_.schedule, state_.outdoor);
    params.tint = daylight.tint;
    const auto lights = state_.mapLights.of(core_.map.document.id);
    for (std::size_t index = 0; index < lights.size(); ++index) {
      const render::MapLight& light = lights[index];
      constexpr float SeedStep = 1.7F;
      state_.shownLights.push_back(
          {.pixel = light.pixel,
           .radius = light.radius,
           .color = light.color,
           .strength = render::lightStrength(light, daylight, state_.lightSeconds,
                                             static_cast<float>(index) * SeedStep)});
    }
  }
  if (core_.graphics.vividColors) {
    params.vibrance = VividVibrance;
    params.contrast = VividContrast;
    params.bloom = VividBloom;
  }
  state_.grade->setParams(params);
  // A scene's own camera moves the models but not the painted background the lights sit on.
  state_.grade->setLights(state_.shownLights,
                          core_.stage.camera ? nullptr : &core_.mapRenderer->camera());
}

} // namespace dwe::app
