#include "light/TimeOfDayLight.hpp"

#include <CoreMath.hpp>
#include <MapDayLight.hpp>
#include <MapDocument.hpp>
#include <MapLiving.hpp>
#include <MapRenderer.hpp>
#include <ModelRenderer.hpp>
#include <RenderMapScene.hpp>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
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

// The light changes this many times an hour of the clock, too little each time to be seen: the map
// is not drawn again for every frame of it.
constexpr double LightSteps = 120.0;

// How long the models take to go over to the light of the ground, and to that of a battle.
constexpr double GroundSeconds = 0.5;

float towards(float target, float now, float step) {
  return std::clamp(target, now - step, now + step);
}

render::MapDayLight momentOf(const ruleset::GameClock& clock,
                             const render::TimeOfDaySchedule& schedule) {
  const double minutes = static_cast<double>(clock.elapsedFrames()) /
                         static_cast<double>(clock.rules().framesPerMinute);
  constexpr double DayMinutes = 24.0 * 60.0;
  const auto day = static_cast<std::int64_t>(minutes / DayMinutes);
  const double hour = (minutes - (static_cast<double>(day) * DayMinutes)) / 60.0;
  return render::mapDayLight(std::floor(hour * LightSteps) / LightSteps, day, schedule);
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
  // The light of the ground has the hour in it.
  const glm::vec3 scale =
      glm::mix(hourScale(), glm::vec3{1.0F}, core_.frame.groundLit) * state_.weatherLight.models;
  for (render::DirectionalLight& light : lighting.lights) {
    light.color *= scale;
  }
  lighting.ambient *= state_.weatherLight.models;
  core_.models->setLighting(lighting);
}

glm::vec3 TimeOfDayLight::hourScale() const {
  if (!state_.gradual) {
    return render::timeOfDayLightScale(state_.time, state_.fixedTime, state_.schedule);
  }
  const auto [day, dusk, night] = state_.gradual->hours;
  return state_.gradual->tint * (glm::vec3{static_cast<float>(day)} +
                                 (static_cast<float>(dusk) * state_.schedule.duskLight) +
                                 (static_cast<float>(night) * state_.schedule.nightLight));
}

void TimeOfDayLight::followDaylight(bool outdoor) {
  render::MapLiving& living = core_.mapRenderer->living();
  const auto before = state_.gradual;
  state_.gradual.reset();
  if (state_.relights && living.look.living && !state_.fixedTime) {
    state_.gradual = momentOf(*state_.clock, state_.schedule);
  }
  if (state_.gradual != before) {
    applyLighting();
  }
  living.light = state_.gradual;
  if (living.light) {
    living.light->clouds *= outdoor ? state_.weatherLight.sunShadow : 0.0F;
    living.light->moonlight *= outdoor ? 1.0F : 0.0F;
  }
}

void TimeOfDayLight::followGround(bool fighting, double seconds) {
  const bool stage = core_.stage.camera.has_value() || core_.stage.lighting.has_value();
  const float target = state_.grounded && !stage ? 1.0F : 0.0F;
  const float step = stage ? 1.0F : static_cast<float>(seconds / GroundSeconds);
  core_.frame.fightLit = towards(fighting ? 1.0F : 0.0F, core_.frame.fightLit, step);
  const float lit = towards(target, core_.frame.groundLit, step);
  if (lit != core_.frame.groundLit) {
    core_.frame.groundLit = lit;
    applyLighting();
  }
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

render::TimeOfDay TimeOfDayLight::enterTime(bool fixedTime, bool relights) {
  state_.clockHour = state_.clock->time().hour;
  state_.time = render::timeOfDayAt(state_.clockHour, state_.schedule);
  state_.fixedTime = fixedTime;
  state_.relights = relights;
  return state_.time;
}

void TimeOfDayLight::lightMap(const assets::MapDocument& map, bool grounded) {
  state_.grounded = grounded;
  core_.frame.groundLit = grounded ? 1.0F : 0.0F;
  state_.mapLighting = mapLighting(map);
  state_.lightingDelay = 0.0;
  applyLighting();
}

} // namespace dwe::app
