#include <GameSession.hpp>
#include <WeatherCrops.hpp>
#include <WorldWeather.hpp>

#include <optional>

namespace dwe::session {

std::int64_t harvestUnderWeather(const WorldWeather& weather, const GameSession& session,
                                 std::int32_t script, std::string_view item, std::int64_t amount) {
  const game::weather::WeatherHarvestRules& rules = weather.rules().harvest;
  if (!weather.effects() || !rules.covers(script, item)) {
    return amount;
  }
  const std::optional<FieldPlace> place = session.field().currentPlace();
  const game::weather::ClimateArea* area = place ? weather.areaOf(place->map) : nullptr;
  const std::int64_t now = weatherHourOf(session);
  if (area == nullptr || now + 1 < rules.lookBackHours) {
    return amount;
  }
  std::int32_t rainy = 0;
  for (std::int64_t hour = now + 1 - rules.lookBackHours; hour <= now; ++hour) {
    rainy += rules.rainy(weather.kindAt(*area, hour)) ? 1 : 0;
  }
  return game::weather::harvestAmount(amount, rules.percentAfter(rainy));
}

} // namespace dwe::session
