#include "light/TimeOfDayLight.hpp"

#include <CoreMath.hpp>
#include <MapDocument.hpp>
#include <MapRenderer.hpp>
#include <ModelRenderer.hpp>
#include <RenderMapScene.hpp>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

#include "scene/FieldCore.hpp"
#include "weather/FieldSeasons.hpp"
#include "weather/FieldWeather.hpp"

namespace dwe::app {

namespace {

// The models' light on a map (map.c: loadMapSetup): its three flat lights, and a fixed ambient of
// 0x800 (half of the GTE's 4096) whatever the map says. GsSetFlatLight takes 8-bit colours that the
// GTE holds << 4 in 4.12 fixed point, so 256 is full intensity. Directions are where the light
// travels, in the original's axes.
render::ModelLighting mapLighting(const assets::MapDocument& map) {
  constexpr float FullColor = 256.0F;
  constexpr float FixedAmbient = 0.5F;
  render::ModelLighting lighting{.lights = {}, .ambient = glm::vec3{FixedAmbient}};
  static_assert(std::tuple_size_v<decltype(map.lights)> ==
                std::tuple_size_v<decltype(lighting.lights)>);
  for (std::size_t index = 0; index < lighting.lights.size(); ++index) {
    const assets::MapLight& light = map.lights[index];
    lighting.lights[index] = {
        .direction = core::fromOriginalAxes(glm::vec3{light.direction}),
        .color = glm::vec3{static_cast<float>(light.color.r), static_cast<float>(light.color.g),
                           static_cast<float>(light.color.b)} /
                 FullColor,
    };
  }
  return lighting;
}

} // namespace

bool TimeOfDayLight::daytimeFadeRunning() const {
  if (state_.lightingDelay > 0.0) {
    return true;
  }
  const std::int32_t hour = state_.clock->time().hour;
  return hour != state_.clockHour && !state_.fixedTime &&
         timeOfDayTurn(hour, state_.time, state_.schedule, state_.sharedClock).has_value();
}

void TimeOfDayLight::matchClock() {
  state_.clockHour = state_.clock->time().hour;
  state_.time = render::timeOfDayAt(state_.clockHour, state_.schedule);
  if (!state_.fixedTime) {
    core_.mapRenderer->colors().setVariant(core_.map.backgroundVariant(state_.time, false), 0.0);
  }
  state_.lightingDelay = 0.0;
  applyLighting();
  fieldWeatherState_.weatherBlend.snap(fieldWeather_.weatherTarget());
  fieldSeasonsState_.seasonBlend.snap(fieldSeasons_.seasonTarget());
}

void TimeOfDayLight::followClock() {
  const std::int32_t hour = state_.clock->time().hour;
  if (hour == state_.clockHour) {
    return;
  }
  state_.clockHour = hour;
  // map.c: renderMap starts the palette fade at the top of the hours where the time of day changes,
  // on maps without a fixed time; tickDaytimeTransition switches the lights when it ends.
  const std::optional<render::TimeOfDay> turn =
      timeOfDayTurn(hour, state_.time, state_.schedule, state_.sharedClock);
  if (!turn) {
    return;
  }
  state_.time = *turn;
  if (!state_.fixedTime) {
    core_.mapRenderer->colors().setVariant(core_.map.backgroundVariant(state_.time, false));
    state_.lightingDelay = render::TimeOfDayFadeSeconds;
  }
}

void TimeOfDayLight::applyLighting() {
  if (core_.stage.lighting) {
    core_.models->setLighting(*core_.stage.lighting);
    return;
  }
  state_.weatherLight = weatherLight(fieldWeather_.weather());
  render::ModelLighting lighting = state_.mapLighting;
  const glm::vec3 scale =
      render::timeOfDayLightScale(state_.time, state_.fixedTime, state_.schedule) *
      state_.weatherLight.models;
  for (render::DirectionalLight& light : lighting.lights) {
    light.color *= scale;
  }
  lighting.ambient *= state_.weatherLight.models;
  core_.models->setLighting(lighting);
}

void TimeOfDayLight::followWeather() {
  if (state_.lightingDelay > 0.0 || core_.stage.lighting) {
    return;
  }
  if (!weatherLight(fieldWeather_.weather()).near(state_.weatherLight)) {
    applyLighting();
  }
}

glm::vec4 TimeOfDayLight::sceneryTint() const {
  return {glm::vec3{1.0F - core_.stage.sceneryDarkness}, 1.0F};
}

render::TimeOfDay TimeOfDayLight::enterTime(bool fixedTime) {
  state_.clockHour = state_.clock->time().hour;
  state_.time = render::timeOfDayAt(state_.clockHour, state_.schedule);
  state_.fixedTime = fixedTime;
  return state_.time;
}

void TimeOfDayLight::lightMap(const assets::MapDocument& map) {
  state_.mapLighting = mapLighting(map);
  state_.lightingDelay = 0.0;
  applyLighting();
}

} // namespace dwe::app
