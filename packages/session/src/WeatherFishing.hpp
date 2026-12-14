#pragma once

#include <SessionSystem.hpp>

#include <cstdint>

namespace dwe::session {

class FishingAdapter;
class GameSession;
class WorldWeather;

struct WeatherFishingDesc {
  // The weather the rules read and the fishing it changes; both must outlive the system.
  const WorldWeather* weather = nullptr;
  FishingAdapter* fishing = nullptr;
};

// The weather's say in fishing (apps/docs/modules/game/weather.md, «Weather effects»): the fish's
// bite chances under the weather where the player stands, given to the rod when it comes out. With
// the weather_effects option off, indoors or without the block, the bites are the original's.
class WeatherFishing final : public SessionSystem {
public:
  explicit WeatherFishing(WeatherFishingDesc desc) : desc_(desc) {}

  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  // The percent the bites gain or lose here and now.
  [[nodiscard]] std::int32_t biteBonus(const GameSession& session) const;

private:
  WeatherFishingDesc desc_;
};

} // namespace dwe::session
