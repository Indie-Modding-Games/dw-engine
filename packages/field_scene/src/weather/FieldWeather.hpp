#pragma once

#include <WeatherClimate.hpp>
#include <WeatherKinds.hpp>
#include <WeatherLook.hpp>
#include <WeatherShelters.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "weather/FieldSeasons.hpp"
#include "weather/WeatherDrawer.hpp"
#include "weather/WeatherGround.hpp"

namespace dwe::app {

struct FieldCore;
struct FieldMistLayerState;
class FieldSeasons;
struct FieldSeasonsState;
struct TimeOfDayLightState;

struct FieldWeatherState {
  // The weather: the pack's climate (none without field/weather), the
  // map's area, the look shown and its drawer.
  std::optional<game::weather::ClimateRules> climate;
  const game::weather::ClimateArea* weatherArea = nullptr;
  std::uint64_t weatherSeed = 0;
  std::optional<game::weather::WeatherRoll> hostWeather;
  bool weatherEnabled = true;
  // The "reduce flashes" option: the storm's lightning swells softly (lightningGlow).
  bool reduceFlashes = false;
  std::optional<game::weather::WeatherKind> forcedWeather;
  game::weather::WeatherBlend weatherBlend;
  // The blend's look as drawn: without its fog under the map's own mist (Misty Trees), which is
  // already the original's fog and with both the field and the battles turn unreadable.
  game::weather::WeatherLook weatherShown;
  double weatherSeconds = 0.0;
  // Where rain and snow stop under roofs (field/weather_shelters.yaml), and the current map's.
  std::optional<game::weather::WeatherShelters> shelters;
  std::vector<game::weather::ShelterRect> mapShelters;
  // The packs' custom weathers (field/weather_kinds.yaml), one --weather forces, the map shown and
  // the custom weather drawn this frame with its strength (null when none, for its sound).
  std::optional<game::weather::WeatherKinds> kinds;
  std::string forcedCustom;
  std::string mapId;
  float falling = 1.0F;
  const game::weather::CustomWeatherKind* customShown = nullptr;
  float customStrength = 0.0F;
  // How wet and snowed on the ground looks (only the look).
  GroundCover ground;
  std::unique_ptr<WeatherDrawer> weatherDrawer;
};

class FieldWeather {
public:
  FieldWeather(FieldCore& core, FieldSeasons& fieldSeasons,
               TimeOfDayLightState& timeOfDayLightState, FieldSeasonsState& fieldSeasonsState,
               FieldMistLayerState& fieldMistLayerState, FieldWeatherState& state)
      : core_(core), fieldSeasons_(fieldSeasons), timeOfDayLightState_(timeOfDayLightState),
        fieldSeasonsState_(fieldSeasonsState), fieldMistLayerState_(fieldMistLayerState),
        state_(state) {}
  // The weather (game::weather, an engine improvement): the playthrough's
  // seed (session::WeatherSeed), whether the option shows it (shown or hidden at once), and a kind
  // forced on every map that has weather (--weather, for captures).
  void setWeatherSeed(std::uint64_t seed);
  void setWeatherEnabled(bool enabled);
  void forceWeather(std::optional<game::weather::WeatherKind> kind);
  [[nodiscard]] bool weatherEnabled() const { return state_.weatherEnabled; }
  // Co-op (#455): this world's roll, the one a host tells its guests, and a guest's field rolling
  // the host's in place of its own (nothing goes back to its own).
  [[nodiscard]] game::weather::WeatherRoll weatherRoll() const {
    return {.seed = state_.weatherSeed, .seasonal = fieldSeasonsState_.seasonsEnabled};
  }
  void followWeather(std::optional<game::weather::WeatherRoll> host);
  // The weather shown this frame, read-only, faded between kinds: its kind, cloud cover, rain,
  // snow and sunshine, each 0 to 1 (WeatherLook). For the lighting pass (dim the light and the
  // shadows under clouds) and the ambience; None on maps without weather or with the option off.
  // Its fog is left out where the map draws its own mist (weatherShown_).
  [[nodiscard]] const game::weather::WeatherLook& weather() const { return state_.weatherShown; }
  // The climate area of the map shown (field/weather.yaml), nothing for a map without weather.
  [[nodiscard]] const game::weather::ClimateArea* weatherArea() const { return state_.weatherArea; }
  // Seconds of weather animation (they stop with the pause): the clock of the particles and of the
  // storm's lightning, which its thunder follows.
  [[nodiscard]] double weatherSeconds() const { return state_.weatherSeconds; }
  // The kind the weather fades to now: the area's for the game time, the forced one, or None.
  [[nodiscard]] game::weather::WeatherKind weatherTarget() const;
  // The game hour since year 0 by the clock (0 without one).
  [[nodiscard]] std::int64_t weatherHour() const;
  // A map was entered: a map of another area (or none) shows its weather at once, one of the same
  // area keeps fading where the last one was.
  // falling: how much of the season's petals and leaves fall on this map, 0 to 1.
  void enterWeatherArea(std::string_view mapId, bool fixedTimeOfDay, float falling);
  void updateWeather(double frameSeconds, bool paused);

private:
  FieldCore& core_;
  FieldSeasons& fieldSeasons_;
  TimeOfDayLightState& timeOfDayLightState_;
  FieldSeasonsState& fieldSeasonsState_;
  FieldMistLayerState& fieldMistLayerState_;
  FieldWeatherState& state_;
};

// A pack's custom weather forced on every map with weather (--weather <its id>), shown over the
// base kind it dresses (cloudy when it dresses none); an id no pack defines forces nothing.
void forceCustomWeather(FieldWeather& weather, FieldWeatherState& state, std::string_view id);

} // namespace dwe::app
