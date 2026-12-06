#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FieldItemPlacement.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>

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

std::optional<assets::ItemHandle> FieldItemPlacement::itemOf(std::int32_t originalItem) const {
  const assets::ItemEntry* entry = inventory_->items().findByOriginalIndex(originalItem);
  if (entry == nullptr) {
    core::logWarning("{}", core::formatMessage(field_items_messages::UnknownItem, originalItem));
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
