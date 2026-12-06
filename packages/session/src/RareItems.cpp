#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <InventoryAdapter.hpp>
#include <RareItems.hpp>
#include <StoryAdapter.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <utility>

#include "field_items_messages.hpp"

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view ChancePercentKey = "chance_percent";
constexpr std::string_view PoolKey = "pool";
constexpr std::string_view MapsKey = "maps";
constexpr std::string_view SpotsKey = "spots";
constexpr std::string_view UnlessTriggerKey = "unless_trigger";
constexpr std::int32_t PercentScale = 100;
// A spot: [column, row], the cell spawn_item takes.
constexpr std::size_t SpotValues = 2;

} // namespace

core::Result<RareItemRules> readRareItemRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, field_items_messages::RareSectionText,
                         {ChancePercentKey, PoolKey, MapsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  RareItemRules rules;
  const YamlNode& chance = reader.field(root, ChancePercentKey);
  rules.chancePercent = reader.integer<std::int32_t>(chance);
  if (rules.chancePercent < 0 || rules.chancePercent > PercentScale) {
    reader.fail(chance, core::formatMessage(field_items_messages::NotPercent, ChancePercentKey));
  }
  for (const YamlNode& item : reader.sequence(reader.field(root, PoolKey), PoolKey)) {
    rules.pool.push_back(reader.text(item));
  }
  const YamlNode& maps = reader.field(root, MapsKey);
  if (!maps.isMapping()) {
    reader.fail(maps, core::formatMessage(field_items_messages::NotMapping, MapsKey));
  }
  for (const core::YamlEntry& entry :
       maps.isMapping() ? maps.entries() : std::span<const core::YamlEntry>{}) {
    if (!reader.expectKeys(entry.value, entry.key, {SpotsKey}, {UnlessTriggerKey})) {
      break;
    }
    RareItemMap map{.spots = {},
                    .unlessTrigger =
                        reader.optionalInteger<std::int32_t>(entry.value, UnlessTriggerKey)};
    for (const YamlNode& spot : reader.sequence(reader.field(entry.value, SpotsKey), SpotsKey)) {
      const auto cell = reader.sequence(spot, SpotsKey, SpotValues);
      if (cell.size() == SpotValues) {
        map.spots.push_back({.column = reader.integer<std::int32_t>(cell[0]),
                             .row = reader.integer<std::int32_t>(cell[1])});
      }
    }
    rules.maps.insert_or_assign(entry.key, std::move(map));
  }
  return reader.finish(std::move(rules), section.file);
}

std::vector<RareItemDrop> rollRareItems(std::span<const assets::CollisionCell> spots,
                                        std::int32_t chancePercent,
                                        std::vector<assets::ItemHandle> eligible,
                                        ruleset::Random& random) {
  std::vector<RareItemDrop> drops;
  for (const assets::CollisionCell& cell : spots) {
    if (eligible.empty()) {
      break;
    }
    if (!random.chance(chancePercent)) {
      continue;
    }
    const auto picked =
        static_cast<std::size_t>(random.below(static_cast<std::int32_t>(eligible.size())));
    drops.push_back({.item = eligible[picked], .cell = cell});
    eligible.erase(eligible.begin() + static_cast<std::ptrdiff_t>(picked));
  }
  return drops;
}

RareItems::RareItems(game::field::FieldItems* items, const InventoryAdapter* inventory,
                     const StoryAdapter* story)
    : items_{items}, inventory_{inventory}, story_{story} {}

core::Result<void> RareItems::readRules(const ruleset::Ruleset& rules) {
  rules_.reset();
  if (const ruleset::Section* rare = rules.section(RareItemsSection)) {
    auto rareRead = readRareItemRules(*rare);
    if (!rareRead) {
      return std::unexpected{rareRead.error()};
    }
    rules_ = std::move(*rareRead);
  }
  return {};
}

bool RareItems::eligible(assets::ItemHandle item) const {
  if (inventory_->inventory().countOf(item) > 0) {
    return false;
  }
  return std::ranges::none_of(items_->ground().slots(),
                              [&](const auto& lying) { return lying && lying->item == item; });
}

bool RareItems::liesOn(assets::CollisionCell cell) const {
  return std::ranges::contains(cells_, cell);
}

void RareItems::lay(std::string_view mapId, float height, ruleset::Random& random) {
  cells_.clear();
  if (!enabled_ || !rules_) {
    return;
  }
  const auto map = rules_->maps.find(mapId);
  if (map == rules_->maps.end()) {
    return;
  }
  if (map->second.unlessTrigger &&
      story_->state().trigger(*map->second.unlessTrigger).value_or(false)) {
    return;
  }
  std::vector<assets::ItemHandle> pool;
  for (const std::string& id : rules_->pool) {
    const std::optional<assets::ItemHandle> item = inventory_->items().handleOf(id);
    if (!item) {
      core::logWarning("{}", core::formatMessage(field_items_messages::UnknownRareItem, id));
    } else if (eligible(*item)) {
      pool.push_back(*item);
    }
  }
  for (const RareItemDrop& drop :
       rollRareItems(map->second.spots, rules_->chancePercent, std::move(pool), random)) {
    if (items_->ground().spawn(drop.item, drop.cell, height)) {
      cells_.push_back(drop.cell);
      core::logDebug("[port:field_items] rare item {} at ({}, {})",
                     inventory_->items().at(drop.item).id, drop.cell.column, drop.cell.row);
    }
  }
}

} // namespace dwe::session
