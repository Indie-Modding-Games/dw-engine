#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FishingTackle.hpp>
#include <InventoryAdapter.hpp>
#include <StoryAdapter.hpp>

#include <algorithm>

#include "fishing_messages.hpp"

namespace dwe::session {

namespace {

using game::fishing::FishingEvent;
using game::fishing::FishingEventKind;
using game::fishing::Rod;

// main/fish.c: getBestFishingRod.
constexpr std::int32_t AmazingRodTrigger = 46;
constexpr std::int32_t OldRodTrigger = 45;
// hasFoodItem: the food's sorting value.
constexpr std::int32_t FoodSorting = 2;

} // namespace

std::vector<game::inventory::Stack>
baitRows(std::span<const std::optional<game::inventory::Stack>> slots,
         const assets::ItemTable& items) {
  std::vector<game::inventory::Stack> rows;
  for (const std::optional<game::inventory::Stack>& slot : slots) {
    if (slot && slot->count > 0 && items.at(slot->item).sortingValue == FoodSorting) {
      rows.push_back(*slot);
    }
  }
  return rows;
}

FishingTackle::FishingTackle(InventoryAdapter* inventory, const StoryAdapter* story)
    : inventory_{inventory}, story_{story} {}

const assets::ItemTable& FishingTackle::items() const {
  return inventory_->items();
}

std::optional<assets::ItemHandle> FishingTackle::itemOfNumber(std::int32_t number) const {
  const assets::ItemTable& items = inventory_->items();
  const auto entries = items.entries();
  const auto found = std::ranges::find(entries, number, &assets::ItemEntry::index);
  if (found == entries.end()) {
    return std::nullopt;
  }
  return items.handleOf(*found);
}

std::optional<Rod> FishingTackle::bestRod() const {
  const auto held = [this](std::int32_t trigger) {
    const core::Result<bool> set = story_->state().trigger(trigger);
    if (!set) {
      core::logWarning("{}", core::formatMessage(fishing_messages::RodTriggerFailed, trigger,
                                                 set.error().message));
      return false;
    }
    return *set;
  };
  if (held(AmazingRodTrigger)) {
    return Rod::Amazing;
  }
  if (held(OldRodTrigger)) {
    return Rod::Old;
  }
  return std::nullopt;
}

std::vector<game::inventory::Stack> FishingTackle::baits() const {
  return baitRows(inventory_->inventory().slots(), inventory_->items());
}

std::int32_t FishingTackle::itemNumber(assets::ItemHandle item) const {
  return inventory_->items().at(item).index;
}

void FishingTackle::eatBait(std::int32_t number) {
  // FISH_tickHookedFish: removeItem of the bait's slot.
  const std::optional<assets::ItemHandle> bait = itemOfNumber(number);
  if (!bait || inventory_->inventory().countOf(*bait) == 0) {
    core::logWarning("{}", core::formatMessage(fishing_messages::BaitNotHeld, number));
    return;
  }
  inventory_->inventory().remove(*bait, 1);
  core::logDebug("[port:fishing] FISH_tickHookedFish (fish.c:3216): bait {} eaten", number);
}

std::optional<FishingCatch> FishingTackle::land(const FishingEvent& event) {
  const std::optional<assets::ItemHandle> item = itemOfNumber(event.value);
  if (!item) {
    core::logWarning("{}", core::formatMessage(fishing_messages::UnknownItemNumber, event.value));
    return std::nullopt;
  }
  game::inventory::Inventory& bag = inventory_->inventory();
  FishingCatch caught{.kind = event.kind == FishingEventKind::FishCaught ? FishingCatch::Kind::Fish
                                                                         : FishingCatch::Kind::Snag,
                      .item = *item,
                      .fishKind = event.fishKind,
                      .size = event.size,
                      .newRecord = false,
                      .kept = bag.hasRoomFor(*item)};
  if (caught.kept) {
    bag.add(*item, 1);
  }
  return caught;
}

} // namespace dwe::session
