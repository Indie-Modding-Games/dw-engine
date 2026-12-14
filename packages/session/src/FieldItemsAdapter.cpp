#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <DailyPickups.hpp>
#include <FieldItemsAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <SectionRules.hpp>
#include <StoryAdapter.hpp>

#include <format>
#include <string>

#include "field_items_messages.hpp"

namespace dwe::session {

FieldItemsAdapter::FieldItemsAdapter(InventoryAdapter& inventory, StoryAdapter& story)
    : inventory_{&inventory}, story_{&story}, rare_{&items_, &inventory, &story},
      placement_{&inventory}, pickups_{&items_, &inventory, &story} {}

ruleset::SectionChecks FieldItemsAdapter::sectionChecks() const {
  return {{std::string{FieldItemsSection}, checkWith(readFieldItemRules)},
          {std::string{RareItemsSection}, checkWith(readRareItemRules)}};
}

core::Result<void> FieldItemsAdapter::readRules(const ruleset::Ruleset& rules) {
  const ruleset::Section* section = rules.section(FieldItemsSection);
  if (section == nullptr) {
    core::logDebug("[port:field_items] the ruleset has no field_items section: no ground items");
    items_.setRules({});
    rules_.reset();
    return {};
  }
  auto read = readFieldItemRules(*section);
  if (!read) {
    return std::unexpected{read.error()};
  }
  items_.setRules(read->items);
  rules_ = *read;
  return rare_.readRules(rules);
}

void FieldItemsAdapter::loadMap(std::string_view mapId, std::uint32_t load, float height,
                                ruleset::Random& random) {
  if (!items_.loadMap(mapId, load)) {
    return;
  }
  rare_.lay(mapId, height, random);
  DailyPickups* daily = pickups_.daily();
  if (daily == nullptr) {
    return;
  }
  for (const DailySpot& spot : daily->newLoad(mapId)) {
    const std::optional<assets::ItemHandle> item = inventory_->items().handleOf(spot.item);
    if (item && !daily->takenToday(mapId, spot.cell) &&
        items_.ground().spawn(*item, spot.cell, height)) {
      daily->laid(spot.cell, false);
    }
  }
}

core::Result<void> FieldItemsAdapter::startNewGame(GameSession& session) {
  placement_.bind(session);
  return {};
}

void FieldItemsAdapter::afterLoad(GameSession& session) {
  placement_.bind(session);
}

bool FieldItemsAdapter::spawnItem(std::string_view mapId, const StoryItem& item,
                                  assets::CollisionCell cell, float height, bool daily) {
  items_.enterMap(mapId);
  if (rare_.liesOn(cell)) {
    core::logDebug(
        "[port:field_items] a rare item lies on ({}, {}): the script's item {} stays out",
        cell.column, cell.row, storyItemName(item));
    return true;
  }
  DailyPickups* days = pickups_.daily();
  if (days != nullptr && days->takenToday(mapId, cell, daily)) {
    core::logDebug("[field_items] ({}, {}) was taken today: item {} stays out", cell.column,
                   cell.row, storyItemName(item));
    return true;
  }
  const std::optional<assets::ItemHandle> handle = placement_.itemOf(item);
  const bool spawned =
      handle && items_.ground().spawn(
                    *placement_.placed(mapId, std::format("{},{}", cell.column, cell.row), *handle),
                    cell, height);
  if (spawned && days != nullptr) {
    days->laid(cell, true, daily);
  }
  return spawned;
}

bool FieldItemsAdapter::dropItem(std::string_view mapId, std::string_view item, glm::vec3 position,
                                 const assets::MapCollision& collision,
                                 std::optional<assets::CollisionCell> player) {
  items_.enterMap(mapId);
  const std::optional<assets::ItemHandle> handle = inventory_->items().handleOf(item);
  if (!handle) {
    core::logWarning("{}", core::formatMessage(field_items_messages::UnknownDrop, item));
    return false;
  }
  core::logDebug("[port:field_items] spawnDroppedItems (item.c:2403): {} at ({}, {})", item,
                 position.x, position.z);
  return items_.ground().drop(*handle, position, collision, player);
}

bool FieldItemsAdapter::spawnChest(std::string_view mapId, const StoryItem& item,
                                   glm::vec3 position, std::int32_t rotation,
                                   std::int32_t trigger) {
  items_.enterMap(mapId);
  const std::optional<assets::ItemHandle> original = placement_.itemOf(item);
  if (!original) {
    return false;
  }
  const std::optional<assets::ItemHandle> placed =
      placement_.placed(mapId, std::format("chest{}", trigger), *original);
  const bool taken = story_->state().trigger(trigger).value_or(false);
  return items_.chests().spawn({.item = *placed,
                                .position = position,
                                .rotation = rotation,
                                .trigger = trigger,
                                .taken = taken});
}

} // namespace dwe::session
