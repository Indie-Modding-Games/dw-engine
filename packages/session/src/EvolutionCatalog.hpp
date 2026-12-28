#pragma once

#include <CoreError.hpp>
#include <Evolution.hpp>
#include <EvolutionInputs.hpp>
#include <EvolutionRules.hpp>
#include <EvolutionTables.hpp>
#include <MapTable.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::game::randomizer {
class Randomizer;
} // namespace dwe::game::randomizer

namespace dwe::ruleset {
class Ruleset;
} // namespace dwe::ruleset

namespace dwe::session {

// The evolution rules on their tables as the ruleset gives them (docs/reference/evolution.md):
// the tables, read again for another ruleset, the map table the special rules name, the run's
// evolution picks and what the UI and the developer's tools ask about the forms.
class EvolutionCatalog {
public:
  // `files` (the mounted packs, for the tables and the map table) must outlive the catalog;
  // `tables` already built (tests) are used instead of the ruleset's.
  EvolutionCatalog(const assets::VirtualFileSystem* files,
                   std::optional<game::evolution::EvolutionTables> tables);

  // Reads the evolution section and builds the rules on the tables.
  core::Result<void> read(const ruleset::Ruleset& rules);
  // Hands the run's evolution picks to the rules: each chart target's stage is its pool.
  void bindRandomizer(const game::randomizer::Randomizer& randomizer);

  // The evolution rules, or nullptr before they are read.
  [[nodiscard]] const game::evolution::Evolution* evolution() const {
    return evolution_ ? &*evolution_ : nullptr;
  }
  // The ruleset's evolution scene, or nullptr when it has none (or no evolution rules are read).
  [[nodiscard]] const game::evolution::EvolutionSceneRules* sceneRules() const {
    return evolution_ && evolution_->rules().scene ? &*evolution_->rules().scene : nullptr;
  }
  // The ids of every species the developer's evolve can make the partner
  // (StatReferences::cheatTargets), in the tables' order; empty before the rules are read.
  [[nodiscard]] std::vector<std::string> cheatTargets() const;
  // EvolutionRoutes::drawnAs by name; an unknown species is returned as it is.
  [[nodiscard]] std::string drawnSpecies(std::string_view species) const;
  // The map the special rules take `map` for: the one its entry names (MapEntry::evolvesAs), or
  // itself.
  [[nodiscard]] std::string evolutionMap(std::string_view map) const;
  // The level of a form of the tables; Level::None for an unknown one.
  [[nodiscard]] game::evolution::Level levelOf(std::string_view species) const;
  // The level of the form an evolution item turns into, if it is one.
  [[nodiscard]] std::optional<game::evolution::Level> itemTargetLevel(std::string_view item) const;

private:
  void mapEvolutions();

  const assets::VirtualFileSystem* files_;
  std::optional<game::evolution::EvolutionTables> tables_;
  // The ruleset the tables were read for, when the catalog read them.
  std::optional<std::string> tablesRuleset_;
  std::optional<game::evolution::Evolution> evolution_;
  std::optional<assets::MapTable> maps_;
  std::map<game::evolution::Level, std::vector<std::string>> stagePools_;
  const game::randomizer::Randomizer* randomizer_ = nullptr;
};

} // namespace dwe::session
