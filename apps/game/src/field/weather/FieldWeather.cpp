#include "field/weather/FieldWeather.hpp"

#include <dwe/core/log.hpp>
#include <dwe/game/weather/climate.hpp>
#include <dwe/game/weather/look.hpp>
#include <dwe/render/map_camera.hpp>
#include <dwe/render/map_renderer.hpp>
#include <dwe/render/map_scene.hpp>
#include <dwe/ruleset/game_clock.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "field/light/TimeOfDayLight.hpp"
#include "field/scene/FieldCore.hpp"
#include "field/weather/FieldMistLayer.hpp"
#include "field/weather/FieldSeasons.hpp"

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

} // namespace

void FieldWeather::setWeatherSeed(std::uint64_t seed) {
  state_.weatherSeed = seed;
  state_.weatherBlend.snap(weatherTarget());
}

void FieldWeather::setWeatherEnabled(bool enabled) {
  state_.weatherEnabled = enabled;
  state_.weatherBlend.snap(weatherTarget());
}

void FieldWeather::forceWeather(std::optional<game::weather::WeatherKind> kind) {
  state_.forcedWeather = kind;
  state_.weatherBlend.snap(weatherTarget());
}

void FieldWeather::followWeather(std::optional<game::weather::WeatherRoll> host) {
  if (host == state_.hostWeather) {
    return;
  }
  state_.hostWeather = host;
  state_.weatherBlend.snap(weatherTarget());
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
  if (!sameArea) {
    state_.weatherBlend.snap(weatherTarget());
    fieldSeasonsState_.seasonBlend.snap(fieldSeasons_.seasonTarget());
  }
  core::logDebug("field: map {} weather area {}: {}", mapId, area != nullptr ? area->id : "none",
                 game::weather::weatherKindName(weatherTarget()));
}

void FieldWeather::updateWeather(double frameSeconds, bool paused) {
  state_.weatherBlend.advance(weatherTarget(), frameSeconds);
  fieldSeasonsState_.seasonBlend.advance(fieldSeasons_.seasonTarget(), frameSeconds);
  if (!paused) {
    state_.weatherSeconds += frameSeconds;
  }
  state_.weatherShown =
      weatherOverMap(state_.weatherBlend.look(), fieldMistLayerState_.mistShown.has_value());
  const game::weather::SeasonLook& season = fieldSeasonsState_.seasonBlend.look();
  core_.mapRenderer->setGrade(mapGradeOf(season.grade,
                                         std::clamp(state_.weatherShown.fog, 0.0F, 1.0F),
                                         daylightOf(timeOfDayLightState_.time)));
  const bool drawn = core_.mapRenderer->hasMap() && !core_.frame.mapLayerHidden &&
                     !core_.stage.sceneryHidden && !core_.stage.camera &&
                     (!state_.weatherShown.clear() || !season.neutral());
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
                           .daylight = daylightOf(timeOfDayLightState_.time),
                           .dust = state_.weatherArea != nullptr &&
                                   state_.weatherArea->wind == game::weather::WindDebris::Dust};
  std::vector<WeatherQuad> quads = weatherQuads(state_.weatherShown, frame);
  std::vector<WeatherQuad> falling = seasonQuads(season, state_.weatherShown, frame);
  quads.insert(quads.end(), falling.begin(), falling.end());
  state_.weatherDrawer->set(std::move(quads), inside.origin, inside.size);
}

} // namespace dwe::app
