#include "ShopPresenter.hpp"

#include <NameKeys.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::app {
namespace {

constexpr std::string_view RowsList = "shop.row";
constexpr std::int32_t ShopChoiceCount = 3;
// openRecycleShop: buy or leave.
constexpr std::int32_t RecycleChoiceCount = 2;

screens::ScreenSettings counterSettings(const session::ShopCounter& shop, const ShopVisit& visit) {
  const session::ShopLines& lines = shop.rules().lines;
  // The line the counter shows: the chosen line, or the choice of the shop or the recycle shop.
  std::int32_t lineShown = visit.line;
  if (visit.phase == ShopPhase::Choice) {
    lineShown = shop.recycling() ? lines.recycleChoices : lines.choices;
  }
  return {
      {.name = "shop.phase", .value = std::string{shopPhaseName(visit.phase)}},
      {.name = "shop.mode", .value = std::string{visit.mode == ShopMode::Buy ? "buy" : "sell"}},
      {.name = "shop.line_key", .value = shop.talk().lineKey(lineShown)},
      {.name = "shop.choice_count",
       .value = static_cast<double>(shop.recycling() ? RecycleChoiceCount : ShopChoiceCount)},
      {.name = "shop.bits_key", .value = shop.talk().lineKey(lines.bits)},
      {.name = "shop.money", .value = static_cast<double>(shop.trade().money())},
      {.name = "shop.bits_shown", .value = visit.bitsShown},
      {.name = "shop.saved", .value = static_cast<double>(visit.saved)},
      {.name = "shop.described",
       .value = static_cast<double>(visit.phase == ShopPhase::Description ? visit.cursor : -1)},
  };
}

// The names the shop's lines show: its items' and the species'.
screens::NameKeys shopNames(const ShopScreenDesc& desc) {
  return {desc.species, &desc.shop->trade().items(), nullptr};
}

void addRows(screens::ScreenSettings& out, const ShopScreenDesc& desc, const ShopVisit& visit) {
  const session::ShopCounter& shop = *desc.shop;
  const screens::NameKeys names = shopNames(desc);
  const std::vector<ShopRow> shown = shopRows(shop, visit.mode);
  // The partner's favourite food, which the list marks with the favorite_food option.
  std::optional<std::string> favorite;
  if (desc.inventory != nullptr && desc.session != nullptr && desc.session->playing()) {
    favorite = desc.inventory->parts().catalog.favoriteFood(*desc.session);
  }
  out.push_back({.name = "shop.rows", .value = static_cast<double>(shown.size())});
  for (std::size_t i = 0; i < shown.size(); ++i) {
    const ShopRow& row = shown[i];
    const auto entry = [i](std::string_view field) {
      return screens::listEntryName(RowsList, i, field);
    };
    out.push_back({.name = entry("name"), .value = names.item(row.item)});
    out.push_back({.name = entry("price"), .value = static_cast<double>(row.price)});
    out.push_back({.name = entry("count"), .value = static_cast<double>(row.count)});
    out.push_back({.name = entry("owned"), .value = static_cast<double>(row.owned)});
    out.push_back({.name = entry("enabled"), .value = row.enabled});
    out.push_back({.name = entry("description"), .value = names.itemDescription(row.item)});
    out.push_back(
        {.name = entry("description_species"), .value = names.itemDescriptionSpecies(row.item)});
    out.push_back(
        {.name = entry("favorite"),
         .value = favorite.has_value() && shop.trade().items().at(row.item).id == *favorite});
  }
}

void addAmountBox(screens::ScreenSettings& out, const ShopScreenDesc& desc,
                  const ShopVisit& visit) {
  const session::ShopCounter& shop = *desc.shop;
  const screens::NameKeys names = shopNames(desc);
  const assets::ItemHandle picked = *visit.picked;
  const bool buying = visit.mode == ShopMode::Buy;
  const std::int32_t price =
      buying ? shop.trade().shownBuyPrice(picked) : shop.trade().sellPrice(picked);
  // createItemMenuAmountBox: the total shown stops at the most money.
  const std::int64_t total = std::min<std::int64_t>(static_cast<std::int64_t>(price) * visit.amount,
                                                    shop.trade().maxMoney());
  // Shop extras: what the bag holds and the money the trade leaves.
  const auto money = static_cast<std::int64_t>(shop.trade().money());
  const std::int64_t after =
      buying ? money - total : std::min<std::int64_t>(money + total, shop.trade().maxMoney());
  out.push_back({.name = "shop.amount.name", .value = names.item(picked)});
  out.push_back({.name = "shop.amount.price", .value = static_cast<double>(price)});
  out.push_back({.name = "shop.amount.value", .value = static_cast<double>(visit.amount)});
  out.push_back(
      {.name = "shop.amount.max", .value = static_cast<double>(shopMostAmount(desc, visit))});
  out.push_back({.name = "shop.amount.total", .value = static_cast<double>(total)});
  out.push_back(
      {.name = "shop.amount.step", .value = static_cast<double>(shop.rules().amountStep)});
  out.push_back(
      {.name = "shop.amount.owned", .value = static_cast<double>(shop.trade().owned(picked))});
  out.push_back({.name = "shop.amount.money_after",
                 .value = static_cast<double>(std::max<std::int64_t>(0, after))});
}

} // namespace

std::vector<ShopRow> shopRows(const session::ShopCounter& shop, ShopMode mode) {
  std::vector<ShopRow> shown;
  if (mode == ShopMode::Buy) {
    for (const auto& offer : shop.trade().stock()) {
      shown.push_back({.item = offer.item,
                       .price = shop.trade().shownBuyPrice(offer.item),
                       .count = 0,
                       .owned = shop.trade().owned(offer.item),
                       .enabled = offer.buyable});
    }
    return shown;
  }
  for (const auto& offer : shop.trade().saleOffers()) {
    shown.push_back({.item = offer.item,
                     .price = shop.trade().sellPrice(offer.item),
                     .count = offer.count,
                     .owned = shop.trade().owned(offer.item),
                     .enabled = offer.sellable});
  }
  return shown;
}

std::int32_t shopMostAmount(const ShopScreenDesc& desc, const ShopVisit& visit) {
  if (!visit.picked) {
    return 0;
  }
  if (visit.mode == ShopMode::Buy) {
    return desc.shop->trade().maxPurchase(*desc.session, *visit.picked);
  }
  // A sale's most is the stack the player has.
  for (const auto& offer : desc.shop->trade().saleOffers()) {
    if (offer.item == *visit.picked) {
      return offer.count;
    }
  }
  return 0;
}

screens::ScreenSettings shopSettings(const ShopScreenDesc& desc, const ShopVisit& visit) {
  screens::ScreenSettings out = counterSettings(*desc.shop, visit);
  addRows(out, desc, visit);
  if (visit.picked) {
    addAmountBox(out, desc, visit);
  }
  return out;
}

} // namespace dwe::app
