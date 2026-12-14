#include <FishingAdapter.hpp>
#include <GameSession.hpp>
#include <WeatherFishing.hpp>
#include <WorldWeather.hpp>

namespace dwe::session {

std::int32_t WeatherFishing::biteBonus(const GameSession& session) const {
  if (desc_.weather == nullptr) {
    return 0;
  }
  return desc_.weather->rules().fishing.percentUnder(desc_.weather->kindHere(session));
}

void WeatherFishing::tick(GameSession& session, const ruleset::ClockAdvance& /*advance*/) {
  if (desc_.fishing != nullptr) {
    desc_.fishing->boosts().biteBonus = biteBonus(session);
  }
}

} // namespace dwe::session
