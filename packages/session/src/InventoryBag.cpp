#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <InventoryBag.hpp>
#include <InventoryRules.hpp>
#include <InventoryStacking.hpp>
#include <InventoryYaml.hpp>
#include <ItemCatalog.hpp>
#include <ItemsSetAside.hpp>
#include <SessionMessages.hpp>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using messages::formatMessage;

core::Result<game::inventory::Inventory>
freshInventory(const std::optional<ruleset::Section>& section, bool fairTrades) {
  if (!section) {
    return core::fail(std::string{messages::InventoryNotRead});
  }
  auto rules = game::inventory::parseInventoryRules(*section);
  if (!rules) {
    return std::unexpected{rules.error()};
  }
  if (!fairTrades) {
    rules->fairTrades = {};
  }
  auto stacking = game::inventory::stackingRules().create(*section, game::inventory::StackingPath);
  if (!stacking) {
    return std::unexpected{stacking.error()};
  }
  return game::inventory::Inventory{std::move(*rules), std::move(*stacking)};
}

} // namespace

InventoryBag::InventoryBag(const ItemCatalog* catalog, ItemsSetAside* setAside)
    : catalog_(catalog), setAside_(setAside) {}

core::Result<core::YamlNode> InventoryBag::write() const {
  if (!inventory_) {
    return core::fail(std::string{messages::InventoryNotRead});
  }
  return game::inventory::toYaml(*inventory_, catalog_->items());
}

core::Result<void> InventoryBag::read(const core::YamlNode& state) {
  if (!inventory_) {
    return core::fail(std::string{messages::InventoryNotRead});
  }
  auto dropped = game::inventory::fromYaml(*inventory_, catalog_->items(), state);
  if (!dropped) {
    return std::unexpected{dropped.error()};
  }
  // A removed mod's items leave the bag and wait in their own section; the rest loads.
  for (const game::inventory::DroppedStack& stack : *dropped) {
    core::logWarning("{}", formatMessage(messages::SavedStackDropped, stack.item, stack.count));
  }
  setAside_->reset(std::move(*dropped));
  return {};
}

core::Result<void> InventoryBag::applyRules(const ruleset::Section& section,
                                            const ItemUseRules& itemUse) {
  section_ = section;
  auto fresh = freshInventory(section_, fairTrades_);
  if (!fresh) {
    return std::unexpected{fresh.error()};
  }
  const assets::ItemEffectTable* effectTable = catalog_->effects();
  if (effectTable == nullptr) {
    return core::fail(std::string{messages::InventoryNeedsTables});
  }
  const game::inventory::InventoryRules& inventoryRules = fresh->rules();
  if (auto checked = game::inventory::checkItemIds(inventoryRules, catalog_->items()); !checked) {
    return checked;
  }
  if (auto checked = checkItemUseItems(itemUse, catalog_->items()); !checked) {
    return checked;
  }
  effects_.emplace(*effectTable, inventoryRules.effects);
  if (!inventory_) {
    inventory_.emplace(std::move(*fresh));
    return {};
  }
  auto stacking = game::inventory::stackingRules().create(*section_, game::inventory::StackingPath);
  if (!stacking) {
    return std::unexpected{stacking.error()};
  }
  inventory_->setRules(inventoryRules, std::move(*stacking));
  return {};
}

core::Result<void> InventoryBag::startNewGame() {
  if (!section_) {
    return core::fail(std::string{messages::InventoryNotRead});
  }
  auto fresh = freshInventory(section_, fairTrades_);
  if (!fresh) {
    return std::unexpected{fresh.error()};
  }
  // Script dg 193 empties the boot state's bag; the ruleset's list is what a new game starts with.
  for (const game::inventory::StartingItem& item : fresh->rules().bag.newGameItems) {
    const std::optional<assets::ItemHandle> handle = catalog_->items().handleOf(item.item);
    if (!handle) {
      return core::fail(formatMessage(messages::UnknownStartingItem, item.item));
    }
    fresh->add(*handle, item.count);
  }
  inventory_.emplace(std::move(*fresh));
  return {};
}

core::Result<void> InventoryBag::setFairTrades(bool on) {
  if (on == fairTrades_) {
    return {};
  }
  fairTrades_ = on;
  if (!inventory_) {
    return {};
  }
  auto fresh = freshInventory(section_, fairTrades_);
  if (!fresh) {
    return std::unexpected{fresh.error()};
  }
  auto stacking = game::inventory::stackingRules().create(*section_, game::inventory::StackingPath);
  if (!stacking) {
    return std::unexpected{stacking.error()};
  }
  inventory_->setRules(fresh->rules(), std::move(*stacking));
  return {};
}

game::inventory::Inventory& InventoryBag::inventory() {
  DWE_ASSERT(inventory_.has_value());
  return *inventory_;
}

const game::inventory::Inventory& InventoryBag::inventory() const {
  DWE_ASSERT(inventory_.has_value());
  return *inventory_;
}

std::vector<std::string>
InventoryBag::randomItems(const game::randomizer::Randomizer& randomizer) const {
  std::vector<std::string> pool;
  for (const assets::ItemEntry& entry : catalog_->items().entries()) {
    if (entry.originalIndex && !game::inventory::isKeyItem(entry, inventory().rules().use) &&
        !randomizer.keepsItem(entry.id) && !randomizer.excludesItem(entry.id)) {
      pool.push_back(entry.id);
    }
  }
  std::ranges::sort(pool);
  return pool;
}

} // namespace dwe::session
