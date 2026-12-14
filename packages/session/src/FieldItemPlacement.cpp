#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FieldItemPlacement.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>

#include <string>
#include <variant>

#include "field_items_messages.hpp"

namespace dwe::session {

FieldItemPlacement::FieldItemPlacement(const InventoryAdapter* inventory) : inventory_{inventory} {}

void FieldItemPlacement::bind(const GameSession& session) {
  randomizer_ = &session.rules().randomizer();
  randomItems_.clear();
  if (randomizer_->settings().items) {
    randomItems_ = inventory_->parts().bag.randomItems(*randomizer_);
  }
}

std::optional<assets::ItemHandle> FieldItemPlacement::itemOf(const StoryItem& item) const {
  const assets::ItemEntry* entry = findStoryItem(inventory_->items(), item);
  if (entry == nullptr) {
    core::logWarning("{}", core::formatMessage(std::holds_alternative<std::string>(item)
                                                   ? field_items_messages::UnknownItemId
                                                   : field_items_messages::UnknownItem,
                                               storyItemName(item)));
    return std::nullopt;
  }
  return inventory_->items().handleOf(*entry);
}

std::optional<assets::ItemHandle> FieldItemPlacement::placed(std::string_view mapId,
                                                             std::string_view spot,
                                                             assets::ItemHandle original) const {
  if (randomizer_ == nullptr) {
    return original;
  }
  const auto pick =
      randomizer_->fieldItem(mapId, spot, inventory_->items().at(original).id, randomItems_);
  if (!pick) {
    return original;
  }
  core::logDebug("[randomizer] {} on {} {}: {}", inventory_->items().at(original).id, mapId, spot,
                 *pick);
  return inventory_->items().handleOf(*pick).value_or(original);
}

} // namespace dwe::session
