#pragma once

#include <Fishing.hpp>
#include <FishingRules.hpp>
#include <InventoryStacking.hpp>
#include <ItemTable.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::session {

class InventoryAdapter;
class StoryAdapter;

// The bait menu's rows (fish.c: FISH_openBaitMenu): one per bag slot holding food (hasFoodItem's
// sorting value 2), in the bag's order and with that slot's count, so a second stack of an item is
// a second row. Measured: a bag of Sirloin 3, a non-food item, Meat 5, Sirloin 2 and Giant Meat 4
// lists Sirloin 3, Meat 5, Sirloin 2, Giant Meat 4.
[[nodiscard]] std::vector<game::inventory::Stack>
baitRows(std::span<const std::optional<game::inventory::Stack>> slots,
         const assets::ItemTable& items);

// What the player got from one tick's events, for the screen's messages.
struct FishingCatch {
  enum class Kind : std::uint8_t {
    Fish,
    // Something that got stuck on the hook.
    Snag,
  };
  Kind kind = Kind::Fish;
  assets::ItemHandle item;
  // Fish only: its kind and size in centimetres, and whether it beat the kind's record.
  std::int32_t fishKind = 0;
  std::int32_t size = 0;
  bool newRecord = false;
  // False when the bag had no room and the player let it go.
  bool kept = false;
};

// The player's side of the fishing: the rods the story's triggers give, the food of the bag that
// baits the hook, and the bag the catches go into.
class FishingTackle {
public:
  // The inventory and the story must outlive it.
  FishingTackle(InventoryAdapter* inventory, const StoryAdapter* story);

  // data/items, by which the fishing names its items.
  [[nodiscard]] const assets::ItemTable& items() const;
  // The best rod the player has (getBestFishingRod).
  [[nodiscard]] std::optional<game::fishing::Rod> bestRod() const;
  // The food in the bag, which baits the hook: the bait menu's rows (baitRows).
  [[nodiscard]] std::vector<game::inventory::Stack> baits() const;
  // The item number Fishing::chooseBait takes for a bag item.
  [[nodiscard]] std::int32_t itemNumber(assets::ItemHandle item) const;
  // The bag item of an item number (Fishing::baitItem), or nothing.
  [[nodiscard]] std::optional<assets::ItemHandle> itemOfNumber(std::int32_t number) const;
  // FISH_tickHookedFish: the eaten bait of this item number leaves the bag.
  void eatBait(std::int32_t number);
  // A fish or a snag on the hook goes into the bag when it has room; nothing for an unknown item.
  std::optional<FishingCatch> land(const game::fishing::FishingEvent& event);

private:
  InventoryAdapter* inventory_;
  const StoryAdapter* story_;
};

} // namespace dwe::session
