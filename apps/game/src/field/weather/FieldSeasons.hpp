#pragma once

#include <dwe/game/weather/climate.hpp>
#include <dwe/game/weather/look.hpp>

#include <optional>

namespace dwe::app {

class FieldWeather;
struct FieldWeatherState;

struct FieldSeasonsState {
  bool seasonsEnabled = true;
  std::optional<game::weather::Season> forcedSeason;
  game::weather::SeasonBlend seasonBlend;
};

class FieldSeasons {
public:
  FieldSeasons(FieldWeather& fieldWeather, FieldWeatherState& fieldWeatherState,
               FieldSeasonsState& state)
      : fieldWeather_(fieldWeather), fieldWeatherState_(fieldWeatherState), state_(state) {}
  // The seasons (game::weather, an engine improvement): whether the
  // option shows them (shown or hidden at once; off draws and rolls the weather exactly as without
  // seasons), and a season forced in place of the calendar's (--season, for captures: the look and
  // the name; the weather keeps the calendar's odds).
  void setSeasonsEnabled(bool enabled);
  void forceSeason(std::optional<game::weather::Season> season);
  [[nodiscard]] bool seasonsEnabled() const { return state_.seasonsEnabled; }
  // The calendar's season (or the forced one), on every map; nothing with the option off or a pack
  // without seasons.
  [[nodiscard]] std::optional<game::weather::Season> season() const;
  // The season shown this frame on the map, faded: its grade and its falling petals or leaves;
  // neutral on maps without weather and with the option off.
  [[nodiscard]] const game::weather::SeasonLook& seasonLook() const {
    return state_.seasonBlend.look();
  }
  // The season's look the map fades to now: the area's for the season, or neutral.
  [[nodiscard]] game::weather::SeasonLook seasonTarget() const;

private:
  FieldWeather& fieldWeather_;
  FieldWeatherState& fieldWeatherState_;
  FieldSeasonsState& state_;
};

} // namespace dwe::app
