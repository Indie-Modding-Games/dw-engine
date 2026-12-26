#include <CoreMessage.hpp>
#include <GameSession.hpp>
#include <RandomizerMapEnemies.hpp>
#include <Specialties.hpp>
#include <WeatherSeed.hpp>
#include <WorldWeather.hpp>

#include <algorithm>
#include <utility>

namespace dwe::session {

namespace {

using game::weather::WeatherKind;

// The salt of the spawn rolls, apart from the weather's own.
constexpr std::uint64_t SpawnSalt = 0x535041574EULL;

// Every specialty a weather row may name: the base ones and the ruleset's added ones.
core::Result<void> checkSpecialtyNames(const ruleset::Ruleset& rules,
                                       const game::weather::WeatherEffectRules& effects) {
  auto added = ruleset::readSpecialtyRules(rules);
  if (!added) {
    return std::unexpected{added.error()};
  }
  for (const game::weather::BattleWeatherRow& row : effects.battle) {
    for (const game::weather::SpecialtyChange& change : row.changes) {
      if (!std::ranges::contains(game::weather::BaseSpecialtyNames, change.specialty) &&
          !std::ranges::contains(added->added, change.specialty, &ruleset::AddedSpecialty::id)) {
        return core::fail(core::formatMessage("{}: weather_effects: unknown specialty '{}' in {}",
                                              rules.id(), change.specialty,
                                              game::weather::weatherKindName(row.kind)));
      }
    }
  }
  return {};
}

} // namespace

WorldWeather::WorldWeather(WorldWeatherDesc desc) : files_(desc.files), seed_(desc.seed) {}

ruleset::SectionChecks WorldWeather::sectionChecks() const {
  return {{std::string{game::weather::WeatherEffectsSection},
           game::weather::checkWeatherEffectsSection}};
}

core::Result<void> WorldWeather::readRules(const ruleset::Ruleset& rules) {
  auto effects = game::weather::readWeatherEffectRules(rules);
  if (!effects) {
    return std::unexpected{effects.error()};
  }
  if (auto named = checkSpecialtyNames(rules, *effects); !named) {
    return named;
  }
  rules_ = std::move(*effects);
  if (files_ != nullptr && !climate_) {
    if (auto climate = game::weather::loadClimateRules(*files_); climate) {
      climate_ = std::move(*climate);
    }
    if (auto maps = assets::loadMapTable(*files_); maps) {
      maps_ = std::move(*maps);
    }
  }
  return {};
}

const game::weather::ClimateArea* WorldWeather::areaOf(std::string_view map) const {
  if (!climate_ || map.empty()) {
    return nullptr;
  }
  const assets::MapEntry* entry = maps_ ? maps_->find(map) : nullptr;
  return climate_->areaOf(map, entry != nullptr && entry->fixedTimeOfDay);
}

std::int64_t weatherHourOf(const GameSession& session) {
  const std::int64_t framesPerHour =
      std::int64_t{session.clock().rules().framesPerMinute} * ruleset::MinutesPerHour;
  return framesPerHour > 0 ? session.clock().elapsedFrames() / framesPerHour : 0;
}

WeatherKind WorldWeather::kindAt(const game::weather::ClimateArea& area, std::int64_t hour) const {
  if (!climate_) {
    return WeatherKind::None;
  }
  if (switches_.forced) {
    return *switches_.forced;
  }
  return game::weather::weatherAtHour(*climate_, area, seed_ != nullptr ? seed_->seed() : 0, hour,
                                      switches_.seasonal);
}

WeatherKind WorldWeather::kindOn(const GameSession& session, std::string_view map) const {
  const game::weather::ClimateArea* area = switches_.effects ? areaOf(map) : nullptr;
  return area != nullptr ? kindAt(*area, weatherHourOf(session)) : WeatherKind::None;
}

WeatherKind WorldWeather::kindHere(const GameSession& session) const {
  const std::optional<FieldPlace> place = session.field().currentPlace();
  return place ? kindOn(session, place->map) : WeatherKind::None;
}

std::size_t WorldWeather::swapWildEnemies(const GameSession& session, std::string_view map,
                                          std::span<assets::MapNpc> npcs,
                                          std::span<const std::size_t> wildSlots,
                                          const assets::DigimonTable& species) const {
  const game::weather::SpawnWeatherRow* row = rules_.spawnRow(kindOn(session, map));
  if (row == nullptr) {
    return 0;
  }
  const std::int64_t hour = weatherHourOf(session);
  const std::uint64_t seed = seed_ != nullptr ? seed_->seed() : 0;
  std::size_t swapped = 0;
  for (const std::size_t slot : wildSlots) {
    assets::MapNpc* npc = slot < npcs.size() ? &npcs[slot] : nullptr;
    const assets::DigimonRow* now =
        npc != nullptr && npc->digimon ? species.find(*npc->digimon) : nullptr;
    if (now == nullptr) {
      continue;
    }
    const std::uint64_t roll = game::weather::weatherRoll(seed, map, hour, SpawnSalt + slot);
    const auto picked = game::weather::weatherSpawn(*row, roll, [&](std::string_view id) {
      const assets::DigimonRow* found = species.find(id);
      return found != nullptr && found->level == now->level && found->boneCount > 0;
    });
    const assets::DigimonRow* next = picked ? species.find(*picked) : nullptr;
    if (next == nullptr || next->id == now->id) {
      continue;
    }
    npc->digimon = next->id;
    npc->standIn = true;
    game::randomizer::equipMoves(*next, *npc, game::weather::splitmix(roll ^ SpawnSalt));
    ++swapped;
  }
  return swapped;
}

} // namespace dwe::session
