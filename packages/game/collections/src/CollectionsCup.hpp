#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>

#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The cups of data/tournaments as the cup list reads them, with the fields a pack's cup adds: its
// entry rules, banner, arena, days and game (apps/docs/modding/collections.md). The base cups keep
// the arena script's lists and the table's schedule.
namespace dwe::game::collections {

// Who may enter: every list given must admit the partner; an empty list admits anyone.
struct CupEntryRules {
  // DigimonRow::level: 2 in-training, 3 rookie, 4 champion, 5 ultimate, 6 mega.
  std::vector<std::int32_t> stages;
  // DigimonRow::type: 0 free, 1 data, 2 vaccine, 3 virus.
  std::vector<std::int32_t> attributes;
  // The species' first specialty: 0 fire, 1 battle, 2 air, 3 earth, 4 ice, 5 mech, 6 filth.
  std::vector<std::int32_t> specialties;
  // Species ids.
  std::vector<std::string> species;
};

struct CupEntrant {
  std::string_view species;
  std::int32_t stage = 0;
  std::int32_t attribute = 0;
  std::optional<std::int32_t> specialty;
};

[[nodiscard]] bool admits(const CupEntryRules& rules, const CupEntrant& entrant);

enum class CupGame : std::uint8_t { Battle, Curling };
enum class CurlingMode : std::uint8_t { Singles, Doubles, FreeForAll };

// A curling cup's match: how many teams share the rink and how they play.
struct CurlingCupRules {
  CurlingMode mode = CurlingMode::Singles;
  std::int32_t teams = 2;
  std::vector<std::string> rivals;
};

struct CupDefinition {
  std::string id;
  std::int32_t index = 0;
  std::string name;
  std::string grade;
  // A cup a pack added (the engine numbered it): its won mark is kept by id, not by trigger.
  bool added = false;
  CupGame game = CupGame::Battle;
  std::optional<CupEntryRules> entry;
  // The days of the schedule's cycle it is held, besides the table's schedule.
  std::vector<std::int32_t> days;
  std::string banner;
  std::string arena;
  std::vector<std::string> rivals;
  std::optional<CurlingCupRules> curling;
};

// The cups of data/tournaments, composed; `engineNumbered` are the ids the engine gave an index.
core::Result<std::vector<CupDefinition>>
parseCupDefinitions(const core::YamlNode& document,
                    const std::set<std::string, std::less<>>& engineNumbered,
                    std::int32_t cycleDays);

// The names the data uses for stages, attributes and specialties.
[[nodiscard]] std::optional<std::int32_t> stageNumber(std::string_view name);
[[nodiscard]] std::optional<std::int32_t> attributeNumber(std::string_view name);
[[nodiscard]] std::optional<std::int32_t> specialtyNumber(std::string_view name);
[[nodiscard]] std::string_view stageName(std::int32_t stage);
[[nodiscard]] std::string_view attributeName(std::int32_t attribute);
[[nodiscard]] std::string_view specialtyName(std::int32_t specialty);

} // namespace dwe::game::collections
