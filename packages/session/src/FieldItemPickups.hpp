#pragma once

#include <FieldItems.hpp>
#include <ItemTable.hpp>

#include <cstddef>
#include <cstdint>

namespace dwe::session {

class DailyPickups;
class InventoryAdapter;
class StoryAdapter;

// What taking an item off the ground or out of a chest came to (tamer.c: tamerTickPickupItem,
// tamerTickTakeChest).
enum class TakeOutcome : std::uint8_t {
  Taken,
  // The bag had no room: the item stays where it was.
  BagFull,
  // The chest was taken before.
  Empty,
};

// Takes the field's items into the bag: off the ground, out of a chest (which sets its story
// trigger) or granted by the co-op host.
class FieldItemPickups {
public:
  // The ground items, the inventory and the story must outlive it.
  FieldItemPickups(game::field::FieldItems* items, InventoryAdapter* inventory,
                   StoryAdapter* story);

  // Picks up a ground item into the bag (item.c: pickupItem).
  TakeOutcome pickUp(std::size_t slot);
  // Takes a chest's item into the bag and sets its trigger (tamer.c: tamerTickTakeChest).
  TakeOutcome takeChest(std::size_t chest);
  // An item the co-op host granted this game's player (#357): into the bag. The world shows it
  // taken by the host's word (its chest trigger, its ground list), not by this game's.
  TakeOutcome receive(assets::ItemHandle item);
  // The daily ground pickups a spot taken off the ground counts for; none: every load lays again.
  void attachDaily(DailyPickups* daily) { daily_ = daily; }
  [[nodiscard]] DailyPickups* daily() const { return daily_; }

private:
  game::field::FieldItems* items_;
  InventoryAdapter* inventory_;
  StoryAdapter* story_;
  DailyPickups* daily_ = nullptr;
};

} // namespace dwe::session
