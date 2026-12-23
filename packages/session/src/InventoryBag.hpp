#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <Inventory.hpp>
#include <ItemEffects.hpp>
#include <ItemUseRules.hpp>
#include <Randomizer.hpp>
#include <Ruleset.hpp>
#include <SaveSections.hpp>

#include <optional>
#include <string>
#include <vector>

namespace dwe::session {

class ItemCatalog;
class ItemsSetAside;

// The bag of the inventory section and its item effects; it writes and reads the bag with the
// inventory module's YAML form.
class InventoryBag final : public game::save::SectionSerializer {
public:
  // The catalog and the set-aside section must outlive the bag.
  InventoryBag(const ItemCatalog* catalog, ItemsSetAside* setAside);

  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;

  // Takes the inventory section and the item_use rules checked against data/items: a new bag, or
  // the new rules for the bag already there.
  core::Result<void> applyRules(const ruleset::Section& section, const ItemUseRules& itemUse);
  // A new game's bag, with the ruleset's new-game items (bag.new_game_items).
  core::Result<void> startNewGame();
  // Whether the shops and the merit exchange use the ruleset's fair_trades; the original's prices
  // when off.
  core::Result<void> setFairTrades(bool on);

  // Whether the bag and its effects exist: the rules were read.
  [[nodiscard]] bool ready() const { return inventory_ && effects_; }
  // Whether the bag exists, with or without its effects.
  [[nodiscard]] bool hasInventory() const { return inventory_.has_value(); }
  [[nodiscard]] game::inventory::Inventory& inventory();
  [[nodiscard]] const game::inventory::Inventory& inventory() const;
  // The effects of the items; only when ready().
  [[nodiscard]] const game::inventory::ItemEffects& effects() const { return *effects_; }
  // The items a randomized run may place or drop, sorted: the original's, without key items and
  // the ones the run keeps or excludes.
  [[nodiscard]] std::vector<std::string>
  randomItems(const game::randomizer::Randomizer& randomizer) const;

private:
  const ItemCatalog* catalog_;
  ItemsSetAside* setAside_;
  std::optional<ruleset::Section> section_;
  std::optional<game::inventory::Inventory> inventory_;
  std::optional<game::inventory::ItemEffects> effects_;
  bool fairTrades_ = true;
};

} // namespace dwe::session
