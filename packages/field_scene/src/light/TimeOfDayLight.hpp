#pragma once

#include <GameClock.hpp>
#include <MapDocument.hpp>
#include <ModelRenderer.hpp>
#include <RenderMapScene.hpp>

#include <glm/vec4.hpp>

#include <cstdint>
#include <optional>

#include "weather/WeatherLight.hpp"

namespace dwe::app {

struct FieldCore;
class FieldSeasons;
struct FieldSeasonsState;
class FieldWeather;
struct FieldWeatherState;

// The time of day the field turns to on reaching `hour`, if it turns. map.c: renderMap starts the
// fade only at the hours a time of day starts. A co-op game turns at any hour: its clock may pass
// such an hour unseen (its player held, a jump to the world's time), and every player is to see
// the world's time of day.
[[nodiscard]] inline std::optional<render::TimeOfDay>
timeOfDayTurn(std::int32_t hour, render::TimeOfDay shown, const render::TimeOfDaySchedule& schedule,
              bool sharedClock) {
  const render::TimeOfDay now = render::timeOfDayAt(hour, schedule);
  if (now == shown || (!sharedClock && !render::timeOfDayChangesAt(hour, schedule))) {
    return std::nullopt;
  }
  return now;
}

struct TimeOfDayLightState {
  // The time of day shown, from the field's clock, and whether the current map ignores it.
  render::TimeOfDay time = render::TimeOfDay::Day;
  // The field rules' hours and light scales.
  render::TimeOfDaySchedule schedule;
  const ruleset::GameClock* clock = nullptr;
  std::int32_t clockHour = 0;
  bool fixedTime = false;
  bool sharedClock = false;
  // The map's own lights, and how long until the time of day's change reaches them: the original
  // switches them when the palette fade ends.
  render::ModelLighting mapLighting;
  double lightingDelay = 0.0;
  // The weather's share of the light last applied (FieldWeather::weather()).
  WeatherLight weatherLight;
};

class TimeOfDayLight {
public:
  TimeOfDayLight(FieldCore& core, FieldWeather& fieldWeather, FieldSeasons& fieldSeasons,
                 FieldWeatherState& fieldWeatherState, FieldSeasonsState& fieldSeasonsState,
                 TimeOfDayLightState& state)
      : core_(core), fieldWeather_(fieldWeather), fieldSeasons_(fieldSeasons),
        fieldWeatherState_(fieldWeatherState), fieldSeasonsState_(fieldSeasonsState),
        state_(state) {}
  // map.c: isInDaytimeTransition (inverted): the palette fade between times of day is under way,
  // from the frame the clock enters the hour that starts it (before finishTick follows the clock,
  // as the player's clock tick starts it before the partner's tickConditions) until it ends.
  [[nodiscard]] bool daytimeFadeRunning() const;
  // A co-op game's clock is the world's (timeOfDayTurn).
  void shareClock(bool on) { state_.sharedClock = on; }
  // The clock's time of day at once, its fade, lights and weather done: a co-op guest's clock that
  // took the world's time, or a battle beginning while the field still fades.
  void matchClock();
  void followClock();
  void applyLighting();
  // The lights again when the weather shown has changed them enough, unless a time-of-day change
  // is about to switch them.
  void followWeather();
  void setSchedule(const render::TimeOfDaySchedule& schedule) { state_.schedule = schedule; }
  // map.c: setupMap shows the palette and the lights of the clock's time of day (updateTimeOfDay):
  // the time of day a map entered starts at.
  render::TimeOfDay enterTime(bool fixedTime);
  // The map's models' light (map.c: loadMapSetup), put in place at once.
  void lightMap(const assets::MapDocument& map);
  // The tint of everything but the partner (FieldStage::sceneryDarkness).
  [[nodiscard]] glm::vec4 sceneryTint() const;

private:
  FieldCore& core_;
  FieldWeather& fieldWeather_;
  FieldSeasons& fieldSeasons_;
  FieldWeatherState& fieldWeatherState_;
  FieldSeasonsState& fieldSeasonsState_;
  TimeOfDayLightState& state_;
};

} // namespace dwe::app
