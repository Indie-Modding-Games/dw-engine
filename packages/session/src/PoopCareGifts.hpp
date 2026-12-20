#pragma once

#include <Carer.hpp>
#include <PoopCareTypes.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace dwe::session {

// What the poop cleanup hands over: the bag and scoop, the gifts it draws from (the album's
// missing cards and the items of evolutions not raised yet), and the cards and items it gives to
// the album, the bag or the item keeper.
class PoopCareGifts {
public:
  explicit PoopCareGifts(const PoopCareSetup& setup) : setup_(&setup) {}

  // Whether the player holds the bag and scoop: in the tool box when a tool stands for the kit,
  // else in the bag.
  [[nodiscard]] bool hasKit() const;
  // Whether the shops sell this item now: the kit, while the cleanup is on and the bag lacks it.
  [[nodiscard]] bool sellsInShop(std::string_view item) const;
  // The species id a card of the album shows, empty without it.
  [[nodiscard]] std::string cardDigimon(std::int32_t card) const;
  [[nodiscard]] game::carer::GiftPool giftPool() const;

  // Gives what the notice lists; it says when something went to the item keeper or was lost.
  CareNotice give(CareNotice notice);
  // Gives `count` of an item; what the bag has no room for goes to the item keeper and sets `kept`.
  bool giveItem(std::string_view item, std::int32_t count, bool& kept);

private:
  const PoopCareSetup* setup_;
};

} // namespace dwe::session
