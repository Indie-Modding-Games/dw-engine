#pragma once

#include <BattleCombatant.hpp>
#include <BattleMoves.hpp>
#include <CoreError.hpp>
#include <Traits.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::ruleset {
class Ruleset;
struct SpeciesExtra;
} // namespace dwe::ruleset

namespace dwe::session {

class BattleSpeciesRows;

// What a ruleset's species patches change in a partner's fighter (the hidden content): its type,
// its body's size and its own variants of its moves; and the boosted technique of each species (the
// option boosted_techniques; apps/docs/modules/game/battle.md, «Boosted techniques»).
class BattlePartnerForms {
public:
  // Reads the patches and the boosted_moves section, adding their variants to the catalog.
  core::Result<void> read(const ruleset::Ruleset& rules, const ruleset::SpeciesExtra& extra,
                          const BattleSpeciesRows& rows, game::battle::MoveCatalog& catalog);
  // Gives a fighter of a species its type, its body's size and its move variants.
  void dress(game::battle::Combatant& fighter, std::string_view species) const;
  // Gives a fighter of a species its boosted technique when `known` (move ids) holds it.
  void boost(game::battle::Combatant& fighter, std::string_view species,
             std::vector<std::string> known, const game::battle::MoveCatalog& catalog) const;
  // The species' boosted technique, if the ruleset gives it one it can learn.
  [[nodiscard]] std::optional<std::string_view> boostedMoveOf(std::string_view species) const;
  // The effects of the species' own trait at a level (a versus fighter's, a visitor's).
  [[nodiscard]] ruleset::TraitEffects traitsOf(std::string_view species, std::int32_t level) const;

private:
  core::Result<void> readPatches(const ruleset::SpeciesExtra& extra,
                                 game::battle::MoveCatalog& catalog);
  core::Result<void> readBoosted(const ruleset::Ruleset& rules, const BattleSpeciesRows& rows,
                                 game::battle::MoveCatalog& catalog);

  std::map<std::string, game::battle::DigimonType, std::less<>> types_;
  std::map<std::string, std::map<std::string, std::size_t, std::less<>>, std::less<>> variants_;
  std::map<std::string, float, std::less<>> scales_;
  std::map<std::string, std::pair<std::string, std::size_t>, std::less<>> boosted_;
  ruleset::TraitRules traits_;
};

} // namespace dwe::session
