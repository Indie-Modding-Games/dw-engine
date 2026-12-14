#pragma once

#include <DigimonTable.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>
#include <SessionSystem.hpp>
#include <WeatherClimate.hpp>
#include <WeatherEffects.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

class GameSession;
class WeatherSeed;

struct WorldWeatherDesc {
  // The mounted packs, for field/weather and the map table; they must outlive the system.
  const assets::VirtualFileSystem* files = nullptr;
  // The playthrough's weather seed.
  const WeatherSeed* seed = nullptr;
};

// The weather the rules read (apps/docs/modules/game/weather.md, «Weather effects»): the same pure
// roll the field draws (game::weather::weatherAtHour from the playthrough's seed, the map's area
// and the game hour), seen from the session, and the ruleset's weather_effects section. With the
// weather_effects option off, or on a map without weather, every question answers None.
class WorldWeather final : public SessionSystem {
public:
  explicit WorldWeather(WorldWeatherDesc desc);

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;

  // The weather_effects option.
  void setEffects(bool on) { switches_.effects = on; }
  [[nodiscard]] bool effects() const { return switches_.effects; }
  // Whether the seasons weigh the rolls (the seasons option), as the field's.
  void setSeasonal(bool seasonal) { switches_.seasonal = seasonal; }
  // A kind every map with weather has (--weather), or none for the rolls.
  void forceKind(std::optional<game::weather::WeatherKind> kind) { switches_.forced = kind; }

  [[nodiscard]] const game::weather::WeatherEffectRules& rules() const { return rules_; }
  // The area of a map, none for a map without weather.
  [[nodiscard]] const game::weather::ClimateArea* areaOf(std::string_view map) const;
  // The weather of an area at a game hour, whatever the option.
  [[nodiscard]] game::weather::WeatherKind kindAt(const game::weather::ClimateArea& area,
                                                  std::int64_t hour) const;
  // The weather on a map now: None with the option off or on a map without weather.
  [[nodiscard]] game::weather::WeatherKind kindOn(const GameSession& session,
                                                  std::string_view map) const;
  // The weather where the player stands now.
  [[nodiscard]] game::weather::WeatherKind kindHere(const GameSession& session) const;
  // Gives the map's plain wild enemies (`wildSlots`) the species the weather brings (the spawns
  // block), each of its own stage, with that species' techniques; the number swapped.
  std::size_t swapWildEnemies(const GameSession& session, std::string_view map,
                              std::span<assets::MapNpc> npcs,
                              std::span<const std::size_t> wildSlots,
                              const assets::DigimonTable& species) const;

private:
  const assets::VirtualFileSystem* files_;
  const WeatherSeed* seed_;
  game::weather::WeatherEffectRules rules_;
  std::optional<game::weather::ClimateRules> climate_;
  std::optional<assets::MapTable> maps_;
  struct Switches {
    bool effects = true;
    bool seasonal = false;
    std::optional<game::weather::WeatherKind> forced;
  };
  Switches switches_;
};

// The game hour since year 0, as the field counts it.
[[nodiscard]] std::int64_t weatherHourOf(const GameSession& session);

} // namespace dwe::session
