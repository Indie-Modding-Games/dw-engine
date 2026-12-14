#pragma once

#include <SessionSystem.hpp>
#include <WeatherMood.hpp>

#include <cstdint>
#include <optional>

namespace dwe::session {

class BattleAdapter;
class GameSession;
class WeatherSeed;
class WorldWeather;

struct WeatherCareDesc {
  // The weather the rules read; null: the weather never reaches the partner.
  const WorldWeather* weather = nullptr;
  // The species rows, for the partner's first specialty.
  const BattleAdapter* battle = nullptr;
  // The playthrough's weather seed, for the sickness rolls; null: seed 0.
  const WeatherSeed* seed = nullptr;
};

// What the weather does to the partner's care (apps/docs/modules/game/weather.md, «Weather
// effects»): its happiness under the weather it likes or dislikes, and tiredness and sickness under
// long bad weather, outdoors and with the weather_effects option on.
class WeatherCare final : public SessionSystem {
public:
  explicit WeatherCare(WeatherCareDesc desc) : desc_(desc) {}

  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  // Lets `minutes` game minutes pass under `kind` for the partner's happiness.
  void feelFor(GameSession& session, std::int64_t minutes, game::weather::WeatherKind kind);
  // Lets `minutes` game minutes outdoors pass under `kind` for the exposure block; None is indoors.
  void exposeFor(GameSession& session, std::int64_t minutes, game::weather::WeatherKind kind);
  // The game minutes in a row the partner has spent under bad weather.
  [[nodiscard]] std::int64_t exposedMinutes() const { return exposedMinutes_; }

  // The partner's likes: its species' row, else its first specialty's; none with the option off or
  // without mood rules.
  [[nodiscard]] std::optional<game::weather::WeatherLikes>
  partnerLikes(const GameSession& session) const;

private:
  WeatherCareDesc desc_;
  std::int64_t moodMinutes_ = 0;
  std::int64_t exposedMinutes_ = 0;
};

} // namespace dwe::session
