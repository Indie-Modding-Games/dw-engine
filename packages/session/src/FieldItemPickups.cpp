#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <DailyPickups.hpp>
#include <FieldItemPickups.hpp>
#include <InventoryAdapter.hpp>
#include <StoryAdapter.hpp>

#include "field_items_messages.hpp"

namespace dwe::session {

FieldItemPickups::FieldItemPickups(game::field::FieldItems* items, InventoryAdapter* inventory,
                                   StoryAdapter* story)
    : items_{items}, inventory_{inventory}, story_{story} {}

TakeOutcome FieldItemPickups::pickUp(std::size_t slot) {
  const auto ground = items_->ground().slots();
  if (slot >= ground.size()) {
    return TakeOutcome::Empty;
  }
  const auto& onGround = ground[slot];
  if (!onGround) {
    return TakeOutcome::Empty;
  }
  game::inventory::Inventory& bag = inventory_->inventory();
  const assets::ItemHandle item = onGround->item;
  // tamerTickPickupItem: giveItem(type, 0) only asks whether the bag has room.
  if (!bag.hasRoomFor(item)) {
    core::logDebug("[port:field_items] tamerTickPickupItem (tamer.c:1450): bag full, slot {}",
                   slot);
    return TakeOutcome::BagFull;
  }
  bag.add(item, 1);
  if (daily_ != nullptr) {
    daily_->taken(items_->mapId(), onGround->cell);
  }
  items_->ground().remove(slot);
  core::logDebug("[port:field_items] pickupItem (item.c:2639): '{}' into the bag",
                 inventory_->items().at(item).id);
  return TakeOutcome::Taken;
}

TakeOutcome FieldItemPickups::takeChest(std::size_t chest) {
  const auto chests = items_->chests().slots();
  const auto* placed = chest < chests.size() ? &chests[chest] : nullptr;
  if (placed == nullptr || !placed->has_value() || (*placed)->taken) {
    core::logDebug("[port:field_items] tamerTickTakeChest (tamer.c:1520): chest {} empty", chest);
    return TakeOutcome::Empty;
  }
  const game::field::Chest& found = **placed;
  game::inventory::Inventory& bag = inventory_->inventory();
  const assets::ItemHandle item = found.item;
  if (!bag.hasRoomFor(item)) {
    core::logDebug("[port:field_items] tamerTickTakeChest (tamer.c:1557): bag full, chest {}",
                   chest);
    return TakeOutcome::BagFull;
  }
  const std::int32_t trigger = found.trigger;
  if (auto set = story_->state().setTrigger(trigger, true); !set) {
    core::logWarning("{}", core::formatMessage(field_items_messages::TriggerFailed, trigger,
                                               set.error().message));
  }
  items_->chests().markTaken(chest);
  bag.add(item, 1);
  core::logDebug("[port:field_items] tamerTickTakeChest (tamer.c:1565): '{}' into the bag, "
                 "trigger {} set",
                 inventory_->items().at(item).id, trigger);
  return TakeOutcome::Taken;
}

TakeOutcome FieldItemPickups::receive(assets::ItemHandle item) {
  game::inventory::Inventory& bag = inventory_->inventory();
  if (!bag.hasRoomFor(item)) {
    core::logWarning("coop: no room in the bag for the granted '{}'",
                     inventory_->items().at(item).id);
    return TakeOutcome::BagFull;
  }
  bag.add(item, 1);
  core::logDebug("coop: '{}' granted into the bag", inventory_->items().at(item).id);
  return TakeOutcome::Taken;
}

} // namespace dwe::session
