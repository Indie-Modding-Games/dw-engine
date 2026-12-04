#include "field/weather/FieldSeasons.hpp"

#include <dwe/game/weather/climate.hpp>
#include <dwe/game/weather/look.hpp>

#include <optional>

#include "field/weather/FieldWeather.hpp"

namespace dwe::app {

void FieldSeasons::setSeasonsEnabled(bool enabled) {
  state_.seasonsEnabled = enabled;
  fieldWeatherState_.weatherBlend.snap(fieldWeather_.weatherTarget());
  state_.seasonBlend.snap(seasonTarget());
}

void FieldSeasons::forceSeason(std::optional<game::weather::Season> season) {
  state_.forcedSeason = season;
  state_.seasonBlend.snap(seasonTarget());
}

std::optional<game::weather::Season> FieldSeasons::season() const {
  if (!state_.seasonsEnabled || !fieldWeatherState_.climate ||
      !fieldWeatherState_.climate->hasSeasons()) {
    return std::nullopt;
  }
  if (state_.forcedSeason) {
    return state_.forcedSeason;
  }
  return game::weather::seasonOfHour(*fieldWeatherState_.climate, fieldWeather_.weatherHour());
}

game::weather::SeasonLook FieldSeasons::seasonTarget() const {
  const std::optional<game::weather::Season> now = season();
  if (!now || fieldWeatherState_.weatherArea == nullptr) {
    return {};
  }
  return game::weather::seasonLookOf(*fieldWeatherState_.climate, *fieldWeatherState_.weatherArea,
                                     *now);
}

} // namespace dwe::app
