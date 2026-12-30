#pragma once

#include <Field.hpp>
#include <GameClock.hpp>
#include <GameMode.hpp>
#include <Partner.hpp>
#include <PartnerRules.hpp>
#include <PartnerSpecies.hpp>
#include <Randomizer.hpp>
#include <RulesetRandom.hpp>
#include <SessionRecords.hpp>
#include <SessionRules.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dwe::session {

// The systems' random numbers start from the seed after the partner's, so the two do not repeat
// each other.
inline constexpr std::uint64_t SystemsSeedOffset = 1;

// How the playthrough is played, saved in its own section.
struct ModeState {
  // The game mode (packages/game/modes).
  std::string id{game::modes::DefaultMode};
  // The battle system its battles play (docs/architecture/folder-battle.md).
  std::string battle{game::modes::DefaultBattle};
  // The options this playthrough keeps for itself, over the player's settings.
  std::vector<game::modes::OptionPin> ownOptions;
};

// The game was finished (MAIN_STATE 2): a save made now loads into the after-game with its movie,
// and continues on `map` when the ending's save named one.
struct EndingState {
  bool cleared = false;
  std::optional<std::string> map;
};

// What a session keeps of the playthrough, which its save sections write and read. Not movable: the
// partner points to the rules here.
struct SessionState {
  SessionState(const ruleset::ClockRules& clockRules, game::partner::PartnerRules rules,
               const game::partner::SpeciesTable& species, std::uint64_t seed)
      : clock(clockRules), partnerRules(std::move(rules)), partner(partnerRules, species, seed),
        random(seed + SystemsSeedOffset) {}

  SessionState(const SessionState&) = delete;
  SessionState& operator=(const SessionState&) = delete;
  SessionState(SessionState&&) = delete;
  SessionState& operator=(SessionState&&) = delete;
  ~SessionState() = default;

  // Where the player is now: on the attached field's map, else where the loaded save left them.
  [[nodiscard]] std::optional<FieldPlace> currentPlace() const;
  // Where a save made now continues: the current place, on the map the ending's save names when
  // there is one (main_menu.c: gameClearSave puts getFileCityTopMap in CURRENT_SCREEN and keeps the
  // player's position).
  [[nodiscard]] std::optional<FieldPlace> continuePlace() const;

  ruleset::GameClock clock;
  game::partner::PartnerRules partnerRules;
  game::partner::Partner partner;
  // The random numbers of the systems besides the partner.
  ruleset::Random random;
  SessionRules rules;
  bool playing = false;
  TamerState tamer;
  std::optional<FieldPlace> savedPlace;
  EndingState ending;
  ModeState mode;
  // The randomized run's settings and the ruleset's randomizer rules, saved in their own section.
  game::randomizer::Randomizer randomizer;
  const game::field::Field* field = nullptr;
};

} // namespace dwe::session
