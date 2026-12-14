#pragma once

#include <BattleMoves.hpp>
#include <BattlePartnerForms.hpp>
#include <BattleRules.hpp>
#include <BattleSpeciesRows.hpp>
#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <MoveTable.hpp>
#include <PartnerMoves.hpp>
#include <Ruleset.hpp>

#include <memory>
#include <optional>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

// The battle's tables and rules as the ruleset gives them: the species rows, the move table, the
// battle rules with their move catalog, the partners' forms and the partner_moves rules. A read
// again writes into the rules and the catalog already handed out, so a battle in progress and the
// field go on pointing at valid ones and read the new values.
class BattleTables {
public:
  BattleTables(const assets::VirtualFileSystem* files, std::optional<assets::DigimonTable> digimon,
               std::optional<assets::MoveTable> moves);

  // Reads the battle, boosted_moves and partner_moves sections and builds the move catalog.
  core::Result<void> read(const ruleset::Ruleset& rules);
  // Whether the rules were read: the rules, their section and the catalog exist.
  [[nodiscard]] bool ready() const { return rules_ != nullptr && section_.has_value(); }
  [[nodiscard]] const game::battle::BattleRules& rules() const { return *rules_; }
  // The species each variant borrows its effect points from (effect_common.c: getOriginalType),
  // once the rules are read; null before. It stays valid when the rules are read again.
  [[nodiscard]] const game::battle::EffectRules* effectRules() const {
    return rules_ ? &rules_->effects : nullptr;
  }
  // The battle section, for the enemies' strategies; read once ready.
  [[nodiscard]] const ruleset::Section& section() const { return *section_; }
  [[nodiscard]] const game::battle::MoveCatalog& catalog() const { return *catalog_; }
  [[nodiscard]] const BattleSpeciesRows& species() const { return species_; }
  [[nodiscard]] const assets::MoveTable* moveTable() const {
    return moves_.table ? &*moves_.table : nullptr;
  }
  [[nodiscard]] const BattlePartnerForms& forms() const { return forms_; }
  [[nodiscard]] const PartnerMoveRules& moveRules() const { return moveRules_; }

private:
  core::Result<void> loadMoves(const ruleset::Ruleset& rules);

  const assets::VirtualFileSystem* files_;
  BattleSpeciesRows species_;
  struct LoadedMoves {
    std::optional<assets::MoveTable> table;
    // The ruleset whose table patches the table carries, if it had some.
    std::optional<std::string> patchedBy;
  };
  LoadedMoves moves_;
  std::optional<ruleset::Section> section_;
  std::unique_ptr<game::battle::BattleRules> rules_;
  std::unique_ptr<game::battle::MoveCatalog> catalog_;
  BattlePartnerForms forms_;
  PartnerMoveRules moveRules_;
};

// partner_impl.c: initializePartner: the place of the last move of the species' list that is a
// finisher.
[[nodiscard]] std::optional<MoveSlot> finisherSlot(const assets::DigimonRow& row,
                                                   const game::battle::MoveCatalog& catalog);

} // namespace dwe::session
