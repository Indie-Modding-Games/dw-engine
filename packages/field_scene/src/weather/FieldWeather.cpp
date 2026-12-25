#include "weather/FieldWeather.hpp"

#include <CoreLog.hpp>
#include <GameClock.hpp>
#include <MapCamera.hpp>
#include <MapRenderer.hpp>
#include <RenderMapLayers.hpp>
#include <RenderMapScene.hpp>
#include <WeatherClimate.hpp>
#include <WeatherLook.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "light/TimeOfDayLight.hpp"
#include "scene/FieldCore.hpp"
#include "weather/CustomWeather.hpp"
#include "weather/FieldMistLayer.hpp"
#include "weather/FieldSeasons.hpp"
#include "weather/FogDepth.hpp"
#include "weather/WeatherGround.hpp"
#include "weather/WeatherShelter.hpp"

namespace dwe::app {

namespace {

float daylightOf(render::TimeOfDay time) {
  switch (time) {
  case render::TimeOfDay::Day:
    return 1.0F;
  case render::TimeOfDay::Dusk:
    return 0.5F;
  case render::TimeOfDay::Night:
    return 0.0F;
  }
  return 1.0F;
}
// How much the fog dulls the scenery's colours and lifts it toward its pale haze.
constexpr float FogDulls = 0.35F;
constexpr float FogLifts = 0.05F;
// The season's grade as the map renderer takes it, with the fog's on top (duller and paler); the
// lift (a paler picture) is gentler at night, so the dark stays dark.
render::MapGrade mapGradeOf(const game::weather::SeasonGrade& grade, float fog, float daylight) {
  return {.foliageHue = grade.foliageHue,
          .foliage = grade.foliage,
          .saturation = grade.saturation * (1.0F - (FogDulls * fog)),
          .gain = {grade.gain[0], grade.gain[1], grade.gain[2]},
          .lift = (grade.lift + (FogLifts * fog)) * (0.4F + (0.6F * daylight))};
}

// How far a blended weather is toward its kind's own look, 0 to 1: a custom weather dressing it
// fades in and out with it.
float strengthOf(const game::weather::WeatherLook& look) {
  const float full = game::weather::lookOf(look.kind).intensity();
  return full > 0.0F ? std::clamp(look.intensity() / full, 0.0F, 1.0F) : 0.0F;
}

// The custom weather drawn over a blended weather on a map: the one forced, else the one that
// dresses its kind there.
const game::weather::CustomWeatherKind* customOver(const FieldWeatherState& state,
                                                   const game::weather::WeatherLook& look) {
  if (!state.kinds || state.weatherArea == nullptr || !state.weatherEnabled) {
    return nullptr;
  }
  if (!state.forcedCustom.empty()) {
    return state.kinds->named(state.forcedCustom);
  }
  return state.kinds->dressing(look.kind, state.mapId);
}

// The weather shows `kind` at once, and the ground as it is under it.
void snapWeather(FieldWeatherState& state, game::weather::WeatherKind kind) {
  state.weatherBlend.snap(kind);
  state.ground = settledGround(game::weather::lookOf(kind));
}

std::vector<LayerRect> layerRects(const std::vector<render::DepthLayerQuad>& quads) {
  std::vector<LayerRect> layers;
  layers.reserve(quads.size());
  for (const render::DepthLayerQuad& quad : quads) {
    layers.push_back(
        {.from = quad.position, .to = quad.position + quad.size, .depth = quad.viewDepth});
  }
  return layers;
}

// The fog's grid over the area, and the ground's view depth at a background pixel.
constexpr std::size_t FogColumns = 16;
constexpr std::size_t FogRows = 12;
std::optional<float> groundDepth(const render::MapCamera& camera, glm::vec2 pixel) {
  const std::optional<glm::vec3> ground = camera.groundAt(pixel, 0.0F);
  return ground ? std::optional<float>{camera.viewDepth(*ground)} : std::nullopt;
}

// The fog drawn by how far the scenery is: the depth layers over the background, else the ground
// under each place, from the nearest ground of the whole background. A map whose ground the camera
// never meets keeps the gradient.
void fogByDepth(std::vector<WeatherQuad>& quads, const render::MapCamera& camera,
                const std::vector<LayerRect>& layers) {
  const auto fog = std::ranges::find(quads, WeatherShape::Fog, &WeatherQuad::shape);
  if (fog == quads.end()) {
    return;
  }
  const glm::vec2 size = camera.desc().backgroundSize;
  std::optional<float> nearest;
  for (const float x : {0.0F, 0.25F, 0.5F, 0.75F, 1.0F}) {
    const std::optional<float> depth = groundDepth(camera, {x * size.x, size.y - 1.0F});
    if (depth && *depth > 0.0F && (!nearest || *depth < *nearest)) {
      nearest = depth;
    }
  }
  if (!nearest) {
    return;
  }
  const render::PixelRect inside = camera.backgroundRect();
  const FogDepths depths = fogDepths(FogColumns, FogRows, [&](glm::vec2 at) {
    const glm::vec2 pixel = camera.windowToBackground(inside.origin + (at * inside.size));
    return fogReach(sceneryDepth(pixel, groundDepth(camera, pixel), layers), *nearest);
  });
  std::vector<WeatherQuad> cells = depthFog(*fog, depths);
  const auto at = quads.erase(fog);
  quads.insert(at, cells.begin(), cells.end());
}

} // namespace

void FieldWeather::setWeatherSeed(std::uint64_t seed) {
  state_.weatherSeed = seed;
  snapWeather(state_, weatherTarget());
}

void FieldWeather::setWeatherEnabled(bool enabled) {
  state_.weatherEnabled = enabled;
  snapWeather(state_, weatherTarget());
}

void FieldWeather::forceWeather(std::optional<game::weather::WeatherKind> kind) {
  state_.forcedWeather = kind;
  snapWeather(state_, weatherTarget());
}

void FieldWeather::followWeather(std::optional<game::weather::WeatherRoll> host) {
  if (host == state_.hostWeather) {
    return;
  }
  state_.hostWeather = host;
  snapWeather(state_, weatherTarget());
}

game::weather::WeatherKind FieldWeather::weatherTarget() const {
  if (!state_.weatherEnabled || state_.weatherArea == nullptr || !state_.climate) {
    return game::weather::WeatherKind::None;
  }
  if (state_.forcedWeather) {
    return *state_.forcedWeather;
  }
  // The area's own weather, or a front from an area around it.
  const game::weather::WeatherRoll roll = state_.hostWeather.value_or(weatherRoll());
  return game::weather::weatherAtHour(*state_.climate, *state_.weatherArea, roll.seed,
                                      weatherHour(), roll.seasonal);
}

std::int64_t FieldWeather::weatherHour() const {
  const std::int64_t framesPerHour =
      timeOfDayLightState_.clock != nullptr
          ? static_cast<std::int64_t>(timeOfDayLightState_.clock->rules().framesPerMinute) *
                ruleset::MinutesPerHour
          : 0;
  return framesPerHour > 0 ? timeOfDayLightState_.clock->elapsedFrames() / framesPerHour : 0;
}

void FieldWeather::enterWeatherArea(std::string_view mapId, bool fixedTimeOfDay) {
  const game::weather::ClimateArea* area =
      state_.climate ? state_.climate->areaOf(mapId, fixedTimeOfDay) : nullptr;
  const bool sameArea =
      area != nullptr && state_.weatherArea != nullptr && area->id == state_.weatherArea->id;
  state_.weatherArea = area;
  state_.mapId = std::string{mapId};
  state_.mapShelters =
      state_.shelters ? state_.shelters->of(mapId) : std::vector<game::weather::ShelterRect>{};
  if (!sameArea) {
    snapWeather(state_, weatherTarget());
    fieldSeasonsState_.seasonBlend.snap(fieldSeasons_.seasonTarget());
  }
  core::logDebug("field: map {} weather area {}: {}", mapId, area != nullptr ? area->id : "none",
                 game::weather::weatherKindName(weatherTarget()));
}

void FieldWeather::updateWeather(double frameSeconds, bool paused) {
  state_.weatherBlend.advance(weatherTarget(), frameSeconds);
  fieldSeasonsState_.seasonBlend.advance(fieldSeasons_.seasonTarget(), frameSeconds);
  const game::weather::WeatherLook& blended = state_.weatherBlend.look();
  state_.customShown = customOver(state_, blended);
  state_.customStrength = state_.customShown != nullptr ? strengthOf(blended) : 0.0F;
  state_.weatherShown =
      weatherOverMap(state_.customShown != nullptr
                         ? game::weather::customLook(*state_.customShown, state_.customStrength)
                         : blended,
                     fieldMistLayerState_.mistShown.has_value());
  if (!paused) {
    state_.weatherSeconds += frameSeconds;
    state_.ground = advanceGround(state_.ground, state_.weatherShown, frameSeconds);
  }
  const game::weather::SeasonLook& season = fieldSeasonsState_.seasonBlend.look();
  const float daylight = daylightOf(timeOfDayLightState_.time);
  // The weather falls over a finished picture without changing its colours.
  core_.mapRenderer->colors().setGrade(
      core_.map.images.finished
          ? render::MapGrade{}
          : groundGrade(
                mapGradeOf(season.grade, std::clamp(state_.weatherShown.fog, 0.0F, 1.0F), daylight),
                state_.ground, daylight));
  const bool drawn = core_.mapRenderer->hasMap() && !core_.frame.mapLayerHidden &&
                     !core_.stage.sceneryHidden && !core_.stage.camera &&
                     (!state_.weatherShown.clear() || !season.neutral() || !state_.ground.bare());
  if (!drawn) {
    state_.weatherDrawer->clear();
    return;
  }
  const render::MapCamera& camera = core_.mapRenderer->camera();
  const render::PixelRect inside = camera.backgroundRect();
  const WeatherFrame frame{.areaOrigin = inside.origin,
                           .areaSize = inside.size,
                           .scale = camera.scale(),
                           .scroll = camera.scroll(),
                           .seconds = state_.weatherSeconds,
                           .daylight = daylight,
                           .dust = state_.weatherArea != nullptr &&
                                   state_.weatherArea->wind == game::weather::WindDebris::Dust,
                           .reduceFlashes = state_.reduceFlashes};
  const std::vector<LayerRect> layers = layerRects(core_.mapRenderer->layers().quads());
  std::vector<WeatherQuad> quads = groundQuads(state_.ground, frame);
  std::vector<WeatherQuad> weather = weatherQuads(state_.weatherShown, frame);
  fogByDepth(weather, camera, layers);
  quads.insert(quads.end(), weather.begin(), weather.end());
  if (state_.customShown != nullptr) {
    std::vector<WeatherQuad> custom =
        customQuads(*state_.customShown, state_.customStrength, frame);
    quads.insert(quads.end(), custom.begin(), custom.end());
  }
  std::vector<WeatherQuad> falling = seasonQuads(season, state_.weatherShown, frame);
  quads.insert(quads.end(), falling.begin(), falling.end());
  shelterParticles(
      quads, {.toBackground = [&](glm::vec2 window) { return camera.windowToBackground(window); },
              .shelters = state_.mapShelters,
              .layers = layers});
  state_.weatherDrawer->set(std::move(quads), inside.origin, inside.size);
}

void forceCustomWeather(FieldWeather& weather, FieldWeatherState& state, std::string_view id) {
  const game::weather::CustomWeatherKind* kind = state.kinds ? state.kinds->named(id) : nullptr;
  if (kind == nullptr) {
    core::logWarning("field: no custom weather {} in the packs", id);
    return;
  }
  state.forcedCustom = std::string{id};
  weather.forceWeather(kind->dresses.value_or(game::weather::WeatherKind::Cloudy));
}

} // namespace dwe::app
