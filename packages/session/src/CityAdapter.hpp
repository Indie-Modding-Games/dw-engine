#pragma once

#include <CoreError.hpp>
#include <SessionSystem.hpp>
#include <StoryProsperity.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace dwe::session {

class StoryAdapter;
class StoryPackState;

// A resident listed by species id (a dwe addition) and the points it adds once it joined the city.
struct RosterResident {
  std::string species;
  std::int32_t points = 0;
};

// The ruleset section of the city.
inline constexpr std::string_view CitySection = "city";

struct CityRules {
  game::story::ProsperityRules prosperity;
  // With a roster the points are the recruited residents' (docs/modding/story.md#city-roster);
  // without one, the original's range of species numbers.
  std::optional<std::vector<RosterResident>> roster;
  // Residents counted on top of the original's range.
  std::vector<RosterResident> packResidents;
  // The File City screens a finished game continues on, first match wins.
  std::vector<game::story::CityMapChoice> clearedMap;
};

// Reads the city section; errors name the file and line.
core::Result<CityRules> readCityRules(const ruleset::Section& section);

// The city's prosperity (main.c: recalculatePPandArena): rebuilt from the recruit triggers when a
// new game starts, after a load and before each of the player's saves, as the original does when
// its game loop starts and in writeSavegame. The scripts read it and the triggers to grow the city.
class CityAdapter final : public SessionSystem {
public:
  // The story must outlive the adapter; its rules must be read before the city's.
  explicit CityAdapter(StoryAdapter& story);

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  // Reads the city section; without one the prosperity is left as the scripts make it.
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  // Must tick after the story's start.
  core::Result<void> startNewGame(GameSession& session) override;
  void beforeSave(GameSession& session) override;
  void afterLoad(GameSession& session) override;

  // Rebuilds the prosperity now; nothing without the rules.
  void recalculate();
  // The File City screen a game saved after the ending continues on (map.c: getFileCityTopMap).
  [[nodiscard]] std::optional<std::int32_t> clearedMap() const;
  // Every species that can live in the city, whether it joined and the points it adds, for the
  // player page's City tab (a dwe addition); empty without the rules.
  [[nodiscard]] std::vector<game::story::CityResident> residents() const;
  // The prosperity the scripts read now (the points variable); nothing without the rules.
  [[nodiscard]] std::optional<std::int32_t> prosperity() const;

  // Where the species that join the city by id are kept (story.recruited).
  void attachPackState(StoryPackState* packState) { packState_ = packState; }
  // Whether a species joined the city: by its recruit trigger for a species in the rules' range,
  // otherwise by id.
  [[nodiscard]] bool recruited(std::string_view species) const;
  core::Result<void> setRecruited(std::string_view species, bool recruited);

private:
  StoryAdapter* story_;
  StoryPackState* packState_ = nullptr;
  std::optional<CityRules> rules_;
  // Each species' level by its number, from the story's digimon table.
  std::unordered_map<std::int32_t, std::int32_t> levels_;

  [[nodiscard]] std::int32_t levelOf(std::int32_t species) const;
  [[nodiscard]] std::vector<game::story::CityResident>
  listedResidents(const std::vector<RosterResident>& listed) const;
  void writePoints(std::int64_t points);
};

} // namespace dwe::session
