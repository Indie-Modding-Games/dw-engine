#pragma once

#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <EvolutionExtra.hpp>
#include <EvolutionReferences.hpp>
#include <EvolutionRoutes.hpp>
#include <EvolutionSpecies.hpp>
#include <EvolutionTable.hpp>
#include <ItemEffectTable.hpp>
#include <MoveTable.hpp>
#include <RaiseTable.hpp>

#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::ruleset {
class Ruleset;
} // namespace dwe::ruleset

namespace dwe::game::evolution {

// The table roles of the ruleset manifest that evolution reads (`tables:`).
inline constexpr std::string_view DigimonTableRole = "digimon";
inline constexpr std::string_view RaiseTableRole = "raise";
inline constexpr std::string_view MoveTableRole = "moves";
inline constexpr std::string_view EvolutionTableRole = "evolution";
// Optional: a ruleset that names no item_effects takes the evolution items only from
// data/evolution's item_targets.
inline constexpr std::string_view ItemEffectsTableRole = "item_effects";

// The base pack's tables, resolved for the evolution rules: species, requirements, paths, reference
// stats, move powers and evolution items, all by the indices the original uses.
class EvolutionTables {
public:
  // Resolves the tables: every id they refer to must be in its table. References the extractor
  // wrote as raw numbers outside the Digimon table (a path's -2) are left out. The evolution items'
  // targets are those of the item effects (EVOLUTION_ITEM_TARGET), and data/evolution's
  // item_targets override them item by item, or stand in for them when the item effects are
  // missing.
  static core::Result<EvolutionTables> build(const assets::DigimonTable& digimon,
                                             const assets::RaiseTable& raise,
                                             const assets::MoveTable& moves,
                                             const assets::EvolutionTable& evolution,
                                             const assets::ItemEffectTable& itemEffects = {});

  // Reads the tables a ruleset names (digimon, raise, moves, evolution and, when the ruleset names
  // it, item_effects) and resolves them.
  static core::Result<EvolutionTables> load(const assets::VirtualFileSystem& vfs,
                                            const ruleset::Ruleset& ruleset);

  // Takes the gates, the fallback targets and the Mega step of a ruleset's species patches
  // (EvolutionExtra::read).
  core::Result<void> useExtra(const ruleset::SpeciesExtra& extra);

  [[nodiscard]] const SpeciesCatalogue& catalogue() const { return catalogue_; }
  [[nodiscard]] const EvolutionRoutes& routes() const { return routes_; }
  [[nodiscard]] const StatReferences& references() const { return references_; }
  [[nodiscard]] const EvolutionExtra& extra() const { return extra_; }
  // The move table the tables were built with.
  [[nodiscard]] const assets::MoveTable& moves() const { return moves_; }

  // The catalogue's and the routes' most asked questions.
  [[nodiscard]] Level levelOf(Species species) const { return catalogue_.levelOf(species); }
  [[nodiscard]] std::optional<Species> find(std::string_view id) const {
    return catalogue_.find(id);
  }
  [[nodiscard]] std::string_view idOf(Species species) const { return catalogue_.idOf(species); }
  [[nodiscard]] std::vector<Species> allSpecies() const { return catalogue_.allSpecies(); }
  [[nodiscard]] std::span<const Species> pathTargets(Species from) const {
    return routes_.pathTargets(from);
  }
  [[nodiscard]] std::optional<Species> itemTarget(std::string_view item) const {
    return routes_.itemTarget(item);
  }
  [[nodiscard]] const StatReference* statReference(Species target) const {
    return references_.statReference(target);
  }

private:
  SpeciesCatalogue catalogue_;
  EvolutionRoutes routes_;
  StatReferences references_;
  EvolutionExtra extra_;
  assets::MoveTable moves_;
};

} // namespace dwe::game::evolution
