#pragma once

#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <GameClock.hpp>
#include <Partner.hpp>
#include <PartnerRules.hpp>
#include <PartnerSpecies.hpp>
#include <Ruleset.hpp>
#include <StandInBasePacks.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::game::partner::testing {

template <typename T>
std::string errorOf(const core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

// The game pack's original ruleset, mounted over a stand-in base pack whose tables are empty, so
// the tests need no disc. Not movable: the file systems must stay where the mounted packs point.
class OriginalRuleset {
public:
  explicit OriginalRuleset(std::shared_ptr<const PartnerStrategyRegistries> registries =
                               std::make_shared<const PartnerStrategyRegistries>())
      : registries_(std::move(registries)) {
    auto ruleset = ruleset::loadRuleset(packs_.files(), ruleset::OriginalRuleset,
                                        partnerSectionChecks(registries_));
    REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
    ruleset_ = std::make_unique<ruleset::Ruleset>(std::move(*ruleset));
  }
  OriginalRuleset(const OriginalRuleset&) = delete;
  OriginalRuleset& operator=(const OriginalRuleset&) = delete;
  OriginalRuleset(OriginalRuleset&&) = delete;
  OriginalRuleset& operator=(OriginalRuleset&&) = delete;
  ~OriginalRuleset() = default;

  [[nodiscard]] ruleset::Ruleset& ruleset() { return *ruleset_; }

  // Sets a value as a tuning tool would; the test fails if the ruleset refuses it.
  void set(std::string_view section, std::string_view path, std::string_view yaml) {
    auto changed = ruleset_->setValue(section, path, yaml);
    REQUIRE_MESSAGE(changed.has_value(), errorOf(changed));
  }

  [[nodiscard]] PartnerRules rules() const {
    auto rules = loadPartnerRules(*ruleset_, *registries_);
    REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
    return std::move(*rules);
  }

  [[nodiscard]] ruleset::ClockRules clock() const {
    auto clock = ruleset::readClockRules(*ruleset_);
    REQUIRE_MESSAGE(clock.has_value(), errorOf(clock));
    return *clock;
  }

private:
  std::shared_ptr<const PartnerStrategyRegistries> registries_;
  test_support::StandInBasePacks packs_{DWE_GAME_PACK};
  std::unique_ptr<ruleset::Ruleset> ruleset_;
};

// Eggs in the shape of the base ones (game:egg_1 to game:egg_4), each hatching into one baby.
inline void addTestEggs(SpeciesTable& table) {
  const std::array<std::pair<std::string_view, StatBlock>, 4> eggs{
      std::pair{std::string_view{"bota"}, StatBlock{{90, 110, 10, 11, 9, 10}}},
      std::pair{std::string_view{"puni"}, StatBlock{{120, 100, 16, 8, 8, 6}}},
      std::pair{std::string_view{"poyo"}, StatBlock{{100, 140, 12, 6, 6, 8}}},
      std::pair{std::string_view{"yura"}, StatBlock{{100, 120, 8, 8, 8, 8}}}};
  std::int32_t shell = 0;
  for (const auto& [baby, stats] : eggs) {
    table.addEgg({.id = std::format("test:{}_egg", baby),
                  .baby = std::string{baby},
                  .stats = stats,
                  .shell = shell++,
                  .skin = {}});
  }
}

// Made-up species for the tests, in the shape of the raise table: not the original's data.
inline SpeciesCare babySpecies(std::string id) {
  return {.id = std::move(id),
          .level = Level::Baby,
          .hungerHours = {-1, -1, -1, -1, -1, -1, -1, -1},
          .energyCap = 20,
          .energyThreshold = 5,
          .energyUsage = 1,
          .poopInterval = 6,
          .poopSize = 4,
          .favoriteFood = "milk",
          .sleepPattern = 6,
          .favoredRegion = 1,
          .trainingAptitude = 0,
          .defaultWeight = 5};
}

inline SpeciesCare rookieSpecies(std::string id) {
  return {.id = std::move(id),
          .level = Level::Rookie,
          .hungerHours = {8, 13, 19, -1, -1, -1, -1, -1},
          .energyCap = 60,
          .energyThreshold = 15,
          .energyUsage = 3,
          .poopInterval = 18,
          .poopSize = 8,
          .favoriteFood = "meat",
          .sleepPattern = 2,
          .favoredRegion = 2,
          .trainingAptitude = 1,
          .defaultWeight = 20};
}

inline SpeciesTable testSpecies() {
  SpeciesTable table;
  for (const std::string_view baby : {"bota", "puni", "poyo", "yura"}) {
    table.add(babySpecies(std::string{baby}));
  }
  addTestEggs(table);
  SpeciesCare inTraining = babySpecies("koro");
  inTraining.level = Level::InTraining;
  inTraining.sleepPattern = 7;
  table.add(inTraining);
  table.add(rookieSpecies("agu"));
  SpeciesCare champion = rookieSpecies("greymon");
  champion.level = Level::Champion;
  table.add(champion);
  SpeciesCare scum = rookieSpecies("scum");
  scum.level = Level::Champion;
  table.add(scum);
  SpeciesCare nume = rookieSpecies("nume");
  nume.level = Level::Champion;
  table.add(nume);
  SpeciesCare calm = rookieSpecies("calm");
  calm.careFree = true;
  table.add(calm);
  // A line of neutral forms: in-training, rookie, champion.
  SpeciesCare small = babySpecies("line_small");
  small.level = Level::InTraining;
  small.sleepPattern = 7;
  table.add(small);
  table.add(rookieSpecies("line_mid"));
  SpeciesCare big = rookieSpecies("line_big");
  big.level = Level::Champion;
  table.add(big);
  return table;
}

inline PartnerStats testStats() {
  PartnerStats stats;
  stats.base.values = {1000, 1000, 100, 100, 100, 100};
  stats.currentHp = 1000;
  stats.currentMp = 1000;
  return stats;
}

// Neither copyable nor movable: for a fixture whose members point at each other.
class Pinned {
public:
  Pinned() = default;
  Pinned(const Pinned&) = delete;
  Pinned& operator=(const Pinned&) = delete;
  Pinned(Pinned&&) = delete;
  Pinned& operator=(Pinned&&) = delete;
  ~Pinned() = default;
};

// The meal and toilet levels that put both off for the length of any test.
inline constexpr std::int32_t QuietMinutes = 1'000'000;

// The minutes from the clock's time to this time (the next day if it is past).
inline std::int64_t minutesUntil(const ruleset::GameClock& clock, std::int32_t hour,
                                 std::int32_t minute) {
  const ruleset::GameTime now = clock.time();
  const std::int64_t target = (hour * ruleset::MinutesPerHour) + minute;
  const std::int64_t current = (now.hour * ruleset::MinutesPerHour) + now.minute;
  return target > current ? target - current
                          : target - current + (ruleset::HoursPerDay * ruleset::MinutesPerHour);
}

// A partner raised on a clock, with the rules and species it points to. Not movable.
class Raising : Pinned {
public:
  explicit Raising(PartnerRules rules, std::string_view species = "agu", std::uint64_t seed = 1)
      : rules_(std::move(rules)), species_(testSpecies()), clock_(ruleset::ClockRules{}),
        partner_(rules_, species_, seed) {
    auto started = partner_.lineage().start(species, testStats(), clock_);
    REQUIRE_MESSAGE(started.has_value(), errorOf(started));
  }

  [[nodiscard]] Partner& partner() { return partner_; }
  [[nodiscard]] const PartnerState& state() const { return partner_.state(); }
  [[nodiscard]] ruleset::GameClock& clock() { return clock_; }
  [[nodiscard]] PartnerRules& rules() { return rules_; }
  [[nodiscard]] const SpeciesTable& species() const { return species_; }

  // Plays this many frames, then the events they gave.
  std::vector<PartnerEvent> playFrames(std::int64_t frames, const CareContext& context = {}) {
    const ruleset::ClockAdvance advance = clock_.advanceFrames(frames);
    partner_.tick(clock_, advance, context);
    return partner_.takeEvents();
  }
  std::vector<PartnerEvent> playMinutes(std::int64_t minutes, const CareContext& context = {}) {
    return playFrames(minutes * clock_.rules().framesPerMinute, context);
  }
  std::vector<PartnerEvent> playHours(std::int64_t hours, const CareContext& context = {}) {
    return playFrames(hours * clock_.rules().framesPerMinute * ruleset::MinutesPerHour, context);
  }
  // Plays until the clock shows this time (the next day if it is past).
  std::vector<PartnerEvent> playUntil(std::int32_t hour, std::int32_t minute,
                                      const CareContext& context = {}) {
    const std::int64_t frameOfMinute = clock_.frameOfDay() % clock_.rules().framesPerMinute;
    return playFrames((minutesUntil(clock_, hour, minute) * clock_.rules().framesPerMinute) -
                          frameOfMinute,
                      context);
  }

  // Moves the clock to this time (the next day if it is past) without playing the frames between.
  void skipTo(std::int32_t hour, std::int32_t minute) {
    clock_.advanceFrames(minutesUntil(clock_, hour, minute) * clock_.rules().framesPerMinute);
  }

  // Overwrites the state, for a test that starts from a given need.
  void edit(const std::function<void(PartnerState&)>& change) {
    PartnerState state = partner_.state();
    change(state);
    auto restored = partner_.lineage().restore(std::move(state));
    REQUIRE_MESSAGE(restored.has_value(), errorOf(restored));
  }

  // Puts off the meals and the toilet, so a test sees only the rule it looks at.
  void quiet() {
    edit([](PartnerState& state) {
      state.hunger.foodLevel = QuietMinutes;
      state.toilet.poopLevel = QuietMinutes;
    });
  }

private:
  PartnerRules rules_;
  SpeciesTable species_;
  ruleset::GameClock clock_;
  Partner partner_;
};

inline bool has(const std::vector<PartnerEvent>& events, EventKind kind) {
  return std::ranges::any_of(events, [&](const PartnerEvent& event) { return event.kind == kind; });
}

inline std::int64_t count(const std::vector<PartnerEvent>& events, EventKind kind) {
  return std::ranges::count_if(events,
                               [&](const PartnerEvent& event) { return event.kind == kind; });
}

// The value of the first event of this kind; the test fails if there is none.
inline std::int32_t valueOf(const std::vector<PartnerEvent>& events, EventKind kind) {
  const auto found =
      std::ranges::find_if(events, [&](const PartnerEvent& event) { return event.kind == kind; });
  REQUIRE_MESSAGE(found != events.end(), "no event of kind ", static_cast<int>(kind));
  return found->value;
}

// A lost battle as the battle section settles it in the original (tamer.c: startBattle).
inline BattleConsequences lostBattle(bool hourCrossed, std::int32_t lifetimeHoursLost) {
  return {.result = BattleResult::Lost,
          .injured = false,
          .mood = {.happiness = -30, .discipline = -20, .tiredness = 0},
          .battles = 0,
          .foodChange = 0,
          .livesLost = 1,
          .elapsedMinutes = 20,
          .hourCrossed = hourCrossed,
          .lifetimeHoursLost = lifetimeHoursLost};
}

// Ends the partner's life of old age within the hour.
inline void dieNaturally(Raising& raising) {
  raising.edit([](PartnerState& state) {
    state.life.remainingLifetime = 1;
    state.mood.happiness = 100;
  });
  raising.playHours(1);
  REQUIRE_FALSE(raising.partner().alive());
}

// Rebirth at this tamer level; gives the egg it hatched from.
inline const RebirthEgg& rebirthEgg(Raising& raising, std::int32_t tamerLevel) {
  REQUIRE(raising.partner().lineage().rebirth(raising.clock(), tamerLevel).has_value());
  const std::int32_t reborn = valueOf(raising.partner().takeEvents(), EventKind::Reborn);
  return raising.species().eggs().at(static_cast<std::size_t>(reborn));
}

} // namespace dwe::game::partner::testing
