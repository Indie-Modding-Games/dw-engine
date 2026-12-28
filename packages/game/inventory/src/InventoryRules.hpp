#pragma once

#include <CoreError.hpp>
#include <FairTrades.hpp>
#include <ItemEffectTable.hpp>
#include <ItemTable.hpp>
#include <Ruleset.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The numbers of the inventory: the `inventory` section of a ruleset (rules/<id>/inventory.yaml,
// packages/content/schemas/ruleset_inventory.schema.json, docs/reference/inventory.md).
// Per-item data is not here: it comes from data/items and data/item_effects.
namespace dwe::game::inventory {

// The section's name in a ruleset.
inline constexpr std::string_view SectionName = "inventory";
// The path of the stacking strategy in the section.
inline constexpr std::string_view StackingPath = "bag.stacking";

// The categories of sorting_value (item.c: sortItems).
inline constexpr std::size_t SortCategoryCount = 6;

// An item a new game starts with: its id in data/items and how many.
struct StartingItem {
  std::string item;
  std::int32_t count = 0;

  friend bool operator==(const StartingItem&, const StartingItem&) = default;
};

struct BagRules {
  std::int32_t maxSlots = 0;
  // The sizes the story can give the bag, smallest first.
  std::vector<std::int32_t> slotCounts;
  std::int32_t newGameSlots = 0;
  std::int32_t newGameMoney = 0;
  // What the session puts in the bag on a new game (script dg 193 in the original, which leaves it
  // empty).
  std::vector<StartingItem> newGameItems;
  std::int32_t maxStack = 0;
};

struct UseRules {
  // The item_color values usable in each context.
  std::vector<std::int32_t> fieldColors;
  std::vector<std::int32_t> battleColors;
  // The droppable value that lets an item be thrown away.
  std::int32_t discardDroppable = 0;
  // The droppable value of the key items, which can be neither sold nor thrown away.
  std::int32_t keyItemDroppable = 0;
};

struct ShopRules {
  std::int32_t stockTriggerBase = 0;
  std::int32_t sellDivisor = 1;
  std::int32_t babyDiscountPercent = 0;
  std::int32_t maxAmount = 0;
};

// What a status item does (item.c: handleStatusItems).
struct StatusItemRule {
  std::string item;
  std::optional<std::int32_t> battleStatusCure = std::nullopt;
  std::int32_t hp = 0;
  std::int32_t mp = 0;
  bool protects = false;
  // The rolls under which handleMedicineHealing cures; 0 cures nothing.
  std::int32_t injuryCure = 0;
  std::int32_t sicknessCure = 0;
};

struct ReviveItemRule {
  std::string item;
  std::int32_t hpPercent = 0;
  std::optional<std::int32_t> battleStatusCure = std::nullopt;
};

struct BattleDiskRule {
  std::string item;
  std::int32_t offense = 0;
  std::int32_t defense = 0;
  std::int32_t speed = 0;
};

struct ScriptItemRule {
  std::string item;
  std::int32_t section = 0;
};

struct TamerLevelRule {
  std::vector<std::string> items;
  std::int32_t chancePercent = 0;
  std::int32_t amount = 0;
};

struct FixedEvolutionRule {
  std::string item;
  std::string evolvesTo;
};

// The items that show the healing particles over the partner (item.c: addHealingParticleEffect):
// plainly, with the ring (hasParticle2), or plainly only when they cured its sickness
// (handleMedicineHealing returns 1).
struct HealingParticleRules {
  std::vector<std::string> plain;
  std::vector<std::string> ring;
  std::vector<std::string> sicknessCured;
};

// The logic constants of the item functions; the per-item numbers are in data/item_effects.
struct EffectRules {
  std::int32_t statLimit = 0;
  std::int32_t hpMpLimit = 0;
  std::vector<assets::ItemHandler> consciousOnly;
  std::int32_t doubleFloppyHp = 0;
  std::int32_t doubleFloppyMp = 0;
  std::vector<StatusItemRule> status;
  std::int32_t injuryRoll = 0;
  std::int32_t sicknessRoll = 0;
  std::vector<ReviveItemRule> revive;
  std::int32_t diskLimitPercent = 0;
  std::int32_t diskLimitCap = 0;
  std::vector<BattleDiskRule> disks;
  std::vector<ScriptItemRule> scriptChips;
  std::vector<std::string> toiletChips;
  TamerLevelRule tamerLevel{};
  std::int32_t favouriteEnergyPercent = 0;
  std::int32_t favouriteHappiness = 0;
  std::int32_t poopLevelChange = 0;
  bool evolutionRequiresPreviousLevel = false;
  std::vector<FixedEvolutionRule> fixedEvolutions;
  HealingParticleRules healingParticles;
};

struct InventoryRules {
  BagRules bag{};
  std::int32_t maxMoney = 0;
  // The category order of each sort mode (inventory.c: ITEM_SORT_ORDER).
  std::vector<std::array<std::int32_t, SortCategoryCount>> sortOrders;
  UseRules use{};
  std::int32_t defeatLostPercent = 0;
  // Whether a defeat never takes a key item (isKeyItem).
  bool defeatKeepsKeyItems = false;
  ShopRules shop{};
  FairTrades fairTrades{};
  EffectRules effects{};
};

// Reads the `inventory` section. Unknown and missing keys and values out of range are errors at
// their line.
core::Result<InventoryRules> parseInventoryRules(const ruleset::Section& section);

// Checks that every item the rules name by id is in the session's data/items; the error names the
// rule and the id.
core::Result<void> checkItemIds(const InventoryRules& rules, const assets::ItemTable& items);

// Whether the item is a key item: its droppable value is the ruleset's key_item_droppable.
bool isKeyItem(const assets::ItemEntry& item, const UseRules& rules);

// The section's check for loadRuleset and RulesetStore: it parses the section and checks the
// stacking strategy.
ruleset::SectionCheck inventorySectionCheck();

} // namespace dwe::game::inventory
