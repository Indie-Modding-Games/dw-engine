#include <BattleAdapter.hpp>
#include <GameSession.hpp>
#include <WeatherCare.hpp>
#include <WeatherSeed.hpp>
#include <WorldWeather.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::session {

namespace {

// The salt of the exposure's sickness rolls, apart from the weather's own.
constexpr std::uint64_t ExposureSalt = 0x434F4C44ULL;

// How many exposure steps `minutes` in a row have reached.
std::int64_t exposureSteps(const game::weather::WeatherExposureRules& rules, std::int64_t minutes) {
  return minutes >= rules.afterMinutes ? (minutes - rules.afterMinutes) / rules.everyMinutes : 0;
}

// The name of a species' first specialty: a base one or a ruleset's added one.
std::string_view firstSpecialtyOf(const BattleAdapter& battle, std::string_view species) {
  const assets::DigimonRow* row = battle.tables().species().rowOf(species);
  if (row == nullptr || !row->special[0] || *row->special[0] < 0) {
    return {};
  }
  const auto index = static_cast<std::size_t>(*row->special[0]);
  const auto& base = game::weather::BaseSpecialtyNames;
  if (index < base.size()) {
    return base.at(index);
  }
  const auto& added = battle.tables().rules().affinity.added;
  return index - base.size() < added.size() ? std::string_view{added[index - base.size()].id}
                                            : std::string_view{};
}

} // namespace

std::optional<game::weather::WeatherLikes>
WeatherCare::partnerLikes(const GameSession& session) const {
  if (desc_.weather == nullptr || !desc_.weather->effects() ||
      desc_.weather->rules().mood.everyMinutes <= 0 || !session.partner().alive()) {
    return std::nullopt;
  }
  const std::string& species = session.partner().state().species;
  const std::string_view specialty = desc_.battle != nullptr && desc_.battle->tables().ready()
                                         ? firstSpecialtyOf(*desc_.battle, species)
                                         : std::string_view{};
  return desc_.weather->rules().mood.likesOf(species, specialty);
}

void WeatherCare::tick(GameSession& session, const ruleset::ClockAdvance& advance) {
  if (advance.minutes > 0 && desc_.weather != nullptr) {
    const game::weather::WeatherKind kind = desc_.weather->kindHere(session);
    feelFor(session, advance.minutes, kind);
    exposeFor(session, advance.minutes, kind);
  }
}

void WeatherCare::exposeFor(GameSession& session, std::int64_t minutes,
                            game::weather::WeatherKind kind) {
  const game::weather::ExposureRow* row = desc_.weather != nullptr && desc_.weather->effects() &&
                                                  session.partner().alive() &&
                                                  desc_.weather->rules().exposure.everyMinutes > 0
                                              ? desc_.weather->rules().exposure.row(kind)
                                              : nullptr;
  const std::optional<game::weather::WeatherLikes> likes = partnerLikes(session);
  if (row == nullptr || (likes && likes->likes == kind)) {
    exposedMinutes_ = 0;
    return;
  }
  const game::weather::WeatherExposureRules& rules = desc_.weather->rules().exposure;
  const std::int64_t before = exposureSteps(rules, exposedMinutes_);
  exposedMinutes_ += minutes;
  const std::int64_t steps = exposureSteps(rules, exposedMinutes_) - before;
  const std::uint64_t seed = desc_.seed != nullptr ? desc_.seed->seed() : 0;
  const std::int64_t hour = weatherHourOf(session);
  for (std::int64_t step = 0; step < steps; ++step) {
    session.partner().mood().feel({.tiredness = row->tiredness});
    const std::uint64_t roll =
        game::weather::weatherRoll(seed, game::weather::weatherKindName(kind), hour,
                                   ExposureSalt + static_cast<std::uint64_t>(before + step));
    if (std::cmp_less(roll % 100, row->sickness)) {
      session.partner().health().catchSickness();
    }
  }
}

void WeatherCare::feelFor(GameSession& session, std::int64_t minutes,
                          game::weather::WeatherKind kind) {
  const std::optional<game::weather::WeatherLikes> likes = partnerLikes(session);
  if (!likes) {
    moodMinutes_ = 0;
    return;
  }
  const game::weather::WeatherMoodRules& mood = desc_.weather->rules().mood;
  moodMinutes_ += minutes;
  const std::int64_t steps = moodMinutes_ / mood.everyMinutes;
  moodMinutes_ %= mood.everyMinutes;
  const std::int32_t change = mood.changeUnder(*likes, kind);
  if (steps > 0 && change != 0) {
    session.partner().mood().feel({.happiness = change * static_cast<std::int32_t>(steps)});
  }
}

} // namespace dwe::session
