#pragma once

#include <Inventory.hpp>
#include <InventoryBag.hpp>
#include <InventoryShop.hpp>
#include <InventoryUse.hpp>
#include <ItemCatalog.hpp>
#include <ItemsSetAside.hpp>
#include <PartnerItemUse.hpp>
#include <SessionSystem.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

class EvolutionAdapter;

// The save section of the bag and the money.
inline constexpr std::string_view InventorySaveName = "inventory";

struct InventoryAdapterDesc {
  // The mounted packs, for data/items and data/item_effects; they must outlive the adapter.
  const assets::VirtualFileSystem* files = nullptr;
  // Tables already built (tests); otherwise they are read once from the packs.
  std::optional<assets::ItemTable> items;
  std::optional<assets::ItemEffectTable> effects;
  // Where evolution items go; without it they do nothing. It must outlive the adapter.
  EvolutionAdapter* evolution = nullptr;
};

// Glues the inventory to the partner and the session (apps/docs/reference/inventory.md): owns the
// bag, gives the items' effects to the partner, saves the bag and asks for the key item autosave.
class InventoryAdapter final : public SessionSystem {
public:
  explicit InventoryAdapter(InventoryAdapterDesc desc);

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  // The bag of the inventory section, with the ruleset's new-game items (bag.new_game_items).
  core::Result<void> startNewGame(GameSession& session) override;

  template <class Self>
  [[nodiscard]] auto& catalog(this Self& self) {
    return std::forward_like<Self&>(self.catalog_);
  }
  template <class Self>
  [[nodiscard]] auto& bag(this Self& self) {
    return std::forward_like<Self&>(self.bag_);
  }
  template <class Self>
  [[nodiscard]] auto& partnerUse(this Self& self) {
    return std::forward_like<Self&>(self.partnerUse_);
  }

  // Uses one of an item in battle on `target` (inventory.c: selectOptionMenu with GAME_STATE 1):
  // only the items whose item_color allows battle; the partner never refuses it and it is consumed
  // when thrown (main.c: startThrowingItem).
  core::Result<game::inventory::UseResult> useInBattle(assets::ItemHandle item,
                                                       game::inventory::ItemEffectTarget& target);
  // Buys from a shop, with the baby discount when the partner's level gets it; a key item asks for
  // the autosave.
  core::Result<game::inventory::Purchase> buy(GameSession& session, assets::ItemHandle item,
                                              std::int32_t amount,
                                              const game::inventory::StockTriggers& triggers);
  // A lost battle takes stacks away at random (script_common.c: handleItemLoss), with the session's
  // random numbers.
  std::vector<game::inventory::Stack> loseOnDefeat(GameSession& session);
  // Hears of the stacks a lost battle takes away (the shop's recycle stock keeps them).
  void setLossListener(std::function<void(const std::vector<game::inventory::Stack>&)> listener) {
    lossListener_ = std::move(listener);
  }

  // The bag, for the menus and the other adapters; only after the rules were read.
  [[nodiscard]] game::inventory::Inventory& inventory() { return bag_.inventory(); }
  [[nodiscard]] const game::inventory::Inventory& inventory() const { return bag_.inventory(); }
  [[nodiscard]] const assets::ItemTable& items() const { return catalog_.items(); }
  // The loaded save's stacks whose items no mounted pack has: kept in the save until they are back.
  [[nodiscard]] const std::vector<game::inventory::DroppedStack>& itemsSetAside() const {
    return setAside_.stacks();
  }

private:
  ItemCatalog catalog_;
  ItemsSetAside setAside_;
  InventoryBag bag_;
  PartnerItemUse partnerUse_;
  std::function<void(const std::vector<game::inventory::Stack>&)> lossListener_;
};

} // namespace dwe::session
