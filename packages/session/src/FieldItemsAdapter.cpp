#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FieldItemsAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <StoryAdapter.hpp>

#include <format>
#include <string>

#include "field_items_messages.hpp"

namespace dwe::session {

FieldItemsAdapter::FieldItemsAdapter(InventoryAdapter& inventory, StoryAdapter& story)
    : inventory_{&inventory}, story_{&story}, rare_{&items_, &inventory, &story},
      placement_{&inventory}, pickups_{&items_, &inventory, &story} {}

ruleset::SectionChecks FieldItemsAdapter::sectionChecks() const {
  return {
      {std::string{FieldItemsSection},
       [](const ruleset::Section& section) -> core::Result<void> {
         auto rules = readFieldItemRules(section);
         if (!rules) {
           return std::unexpected{rules.error()};
         }
         return {};
       }},
      {std::string{RareItemsSection}, [](const ruleset::Section& section) -> core::Result<void> {
         auto rules = readRareItemRules(section);
         if (!rules) {
           return std::unexpected{rules.error()};
         }
         return {};
       }}};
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
}

core::Result<void> FieldItemsAdapter::startNewGame(GameSession& session) {
  placement_.bind(session);
  return {};
}

void FieldItemsAdapter::afterLoad(GameSession& session) {
  placement_.bind(session);
}

bool FieldItemsAdapter::spawnItem(std::string_view mapId, std::int32_t originalItem,
                                  assets::CollisionCell cell, float height) {
  items_.enterMap(mapId);
  if (rare_.liesOn(cell)) {
    core::logDebug(
        "[port:field_items] a rare item lies on ({}, {}): the script's item {} stays out",
        cell.column, cell.row, originalItem);
    return true;
  }
  const std::optional<assets::ItemHandle> item = placement_.itemOf(originalItem);
  return item && items_.ground().spawn(
                     *placement_.placed(mapId, std::format("{},{}", cell.column, cell.row), *item),
                     cell, height);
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

bool FieldItemsAdapter::spawnChest(std::string_view mapId, std::int32_t originalItem,
                                   glm::vec3 position, std::int32_t rotation,
                                   std::int32_t trigger) {
  items_.enterMap(mapId);
  const std::optional<assets::ItemHandle> original = placement_.itemOf(originalItem);
  if (!original) {
    return false;
  }
  const std::optional<assets::ItemHandle> item =
      placement_.placed(mapId, std::format("chest{}", trigger), *original);
  const bool taken = story_->state().trigger(trigger).value_or(false);
  return items_.chests().spawn({.item = *item,
                                .position = position,
                                .rotation = rotation,
                                .trigger = trigger,
                                .taken = taken});
}

} // namespace dwe::session
