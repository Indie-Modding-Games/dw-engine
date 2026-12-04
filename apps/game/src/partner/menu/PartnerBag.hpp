#pragma once

#include <dwe/assets/item_table.hpp>
#include <dwe/game/inventory/use.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app {

// The item a bag result names, as the key of its name.
inline constexpr std::string_view BagResultItemSetting = "bag.result_item";
// Between the two numbers of bag_move ("from to") and of give_item ("<item id> <count>").
inline constexpr char BagMoveSeparator = ' ';

// The bag's key for what a use came to (partner_menu.bag_result.*).
[[nodiscard]] std::string_view bagResultKeyOf(game::inventory::UseOutcome outcome);
// A slot or a count written as digits only.
[[nodiscard]] std::optional<std::size_t> parseBagNumber(std::string_view text);
// The partner's status as the status page shows it (the partner.* settings); empty with no game.
[[nodiscard]] screens::ScreenSettings partnerStatusOf(const PartnerMenuDesc& desc);

// The partner menu's bag (inventory.c: tickInventoryUI): its use, move, drop and sort on the
// inventory adapter, the result each shows, and the partner and bag views it publishes.
class PartnerBag {
public:
  PartnerBag(const PartnerMenuDesc& desc, game::inventory::UseContext context)
      : desc_{&desc}, context_{context} {}

  // The partner's and the bag's views, while a game runs.
  void publish() const;
  void result(std::string_view key, std::optional<assets::ItemHandle> item) const;
  void use(double slot) const;
  // `text` is "from to".
  void move(const std::string& text) const;
  void drop(double slot) const;
  void sort(double mode) const;

private:
  void feed(assets::ItemHandle item) const;

  const PartnerMenuDesc* desc_;
  game::inventory::UseContext context_;
};

} // namespace dwe::app
