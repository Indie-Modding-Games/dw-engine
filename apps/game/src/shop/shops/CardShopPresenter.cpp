#include "CardShopPresenter.hpp"

#include <NameKeys.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace dwe::app {
namespace {

using game::inventory::SoldCard;
using session::CardShopKind;

constexpr std::string_view CardShopRowList = "card_shop.row";

std::string cardName(const session::CardShop& shop, const assets::DigimonTable* species,
                     std::int32_t card) {
  const assets::CardEntry* entry = shop.counter().cards().table().find(card);
  if (entry == nullptr) {
    return {};
  }
  if (!entry->name.empty()) {
    return entry->name;
  }
  return screens::NameKeys{species, nullptr, nullptr}.species(entry->digimon);
}

std::int32_t rarityOf(const session::CardShop& shop, std::int32_t card) {
  const assets::CardEntry* entry = shop.counter().cards().table().find(card);
  return entry == nullptr ? -1 : entry->rarity;
}

screens::ScreenSettings menuSettings(const session::CardShop& shop,
                                     const assets::DigimonTable* species, const CardShopMenu& menu,
                                     std::size_t total) {
  const session::CardShopLines& lines = shop.rules().lines;
  const bool buying = menu.kind == CardShopKind::Buy;
  const bool packs = menu.kind == CardShopKind::Pack;
  std::int32_t line = buying ? lines.today : lines.sellPrompt;
  if (menu.phase == CardShopPhase::Talk) {
    line = lines.soldOut;
  }
  return {
      {.name = "card_shop.phase", .value = std::string{cardShopPhaseName(menu.phase)}},
      {.name = "card_shop.mode", .value = std::string{packs ? "packs" : (buying ? "buy" : "sell")}},
      {.name = "card_shop.speaker",
       .value = screens::NameKeys{species, nullptr, nullptr}.species(menu.keeperSpecies)},
      {.name = "card_shop.line_key", .value = packs ? std::string{} : shop.talk().lineKey(line)},
      {.name = "card_shop.total", .value = static_cast<double>(total)},
      {.name = "card_shop.top", .value = static_cast<double>(menu.list.top)},
      {.name = "card_shop.cursor", .value = static_cast<double>(menu.list.cursor)},
      {.name = "card_shop.choice", .value = static_cast<double>(menu.choice)},
      {.name = "card_shop.confirm_key", .value = shop.talk().confirmKey()},
  };
}

// calculateCardMenuStrings: on the buy list a card the player cannot buy is colour 3, one the
// player holds none of colour 7, and the rest colour 1. The bulk purchase's summary marks a card
// the player held none of with the same ink.
std::string inkOf(const CardShopRow& row, CardShopKind kind) {
  if (kind == CardShopKind::Buy) {
    return !row.choosable ? "stuck" : (row.unheld ? "new" : "");
  }
  return kind == CardShopKind::Pack && row.unheld ? "new" : "";
}

void addRows(screens::ScreenSettings& out, const session::CardShop& shop,
             const assets::DigimonTable* species, const CardShopMenu& menu,
             const std::vector<CardShopRow>& shown) {
  for (std::int32_t i = 0; i < DiscardVisibleRows; ++i) {
    const auto at = static_cast<std::size_t>(menu.list.top + i);
    const std::optional<CardShopRow> row =
        at < shown.size() && shown[at].card ? std::optional{shown[at]} : std::nullopt;
    const auto entry = [i](std::string_view field) {
      return screens::listEntryName(CardShopRowList, static_cast<std::size_t>(i), field);
    };
    out.push_back({.name = entry("name"),
                   .value = row ? cardName(shop, species, *row->card) : std::string{}});
    out.push_back({.name = entry("price"), .value = static_cast<double>(row ? row->price : 0)});
    out.push_back({.name = entry("count"), .value = static_cast<double>(row ? row->copies : 0)});
    out.push_back({.name = entry("rarity"),
                   .value = static_cast<double>(row ? rarityOf(shop, *row->card) : -1)});
    out.push_back({.name = entry("ink"), .value = row ? inkOf(*row, menu.kind) : std::string{}});
  }
}

void addPacks(screens::ScreenSettings& out, const session::CardShop& shop,
              const CardShopMenu& menu) {
  const auto fresh = std::ranges::count_if(
      menu.summary, [](const session::PackSummaryRow& row) { return row.isNew; });
  const std::int64_t price = shop.rules().packPrice;
  out.push_back({.name = "card_shop.packs.value", .value = static_cast<double>(menu.packs.value)});
  out.push_back({.name = "card_shop.packs.most", .value = static_cast<double>(menu.packs.most)});
  out.push_back({.name = "card_shop.packs.price", .value = static_cast<double>(price)});
  out.push_back(
      {.name = "card_shop.packs.total", .value = static_cast<double>(price * menu.packs.value)});
  out.push_back({.name = "card_shop.packs.opened", .value = static_cast<double>(menu.packsOpened)});
  out.push_back({.name = "card_shop.packs.cards", .value = static_cast<double>(menu.cardsDrawn)});
  out.push_back({.name = "card_shop.packs.new", .value = static_cast<double>(fresh)});
}

void addAmountBox(screens::ScreenSettings& out, const session::CardShop& shop,
                  const assets::DigimonTable* species, const CardShopMenu& menu) {
  const std::int32_t card = *menu.picked;
  const std::int32_t price = shop.counter().sellPrice(card).value_or(0);
  // updateItemMenuAmountBoxString: the total shown stops at the most money.
  const std::int64_t total = std::min<std::int64_t>(static_cast<std::int64_t>(price) * menu.amount,
                                                    shop.counter().maxMoney());
  out.push_back({.name = "card_shop.amount.name", .value = cardName(shop, species, card)});
  out.push_back(
      {.name = "card_shop.amount.rarity", .value = static_cast<double>(rarityOf(shop, card))});
  out.push_back({.name = "card_shop.amount.price", .value = static_cast<double>(price)});
  out.push_back({.name = "card_shop.amount.value", .value = static_cast<double>(menu.amount)});
  out.push_back({.name = "card_shop.amount.total", .value = static_cast<double>(total)});
}

} // namespace

std::string_view cardShopPhaseName(CardShopPhase phase) {
  constexpr std::array<std::string_view, 7> Names{"closed", "talk",  "list",   "confirm",
                                                  "amount", "packs", "summary"};
  const auto index = static_cast<std::size_t>(phase);
  return index < Names.size() ? Names.at(index) : "?";
}

std::vector<CardShopRow> cardShopRows(const session::CardShop& shop, const CardShopMenu& menu) {
  std::vector<CardShopRow> shown;
  if (menu.kind == CardShopKind::Pack) {
    for (const session::PackSummaryRow& row : menu.summary) {
      shown.push_back({.card = row.card,
                       .price = 0,
                       .copies = row.count,
                       .choosable = true,
                       .unheld = row.isNew});
    }
    return shown;
  }
  if (menu.kind == CardShopKind::Buy) {
    for (const game::inventory::CardOffer& offer : shop.counter().offers()) {
      if (offer.card == SoldCard) {
        shown.push_back({});
        continue;
      }
      shown.push_back({.card = offer.card,
                       .price = offer.price,
                       .copies = 0,
                       .choosable = offer.buyable,
                       .unheld = offer.unheld});
    }
    return shown;
  }
  for (const auto& row : shop.counter().saleRows()) {
    if (!row) {
      shown.push_back({});
      continue;
    }
    shown.push_back({.card = row->card,
                     .price = shop.counter().sellPrice(row->card).value_or(0),
                     .copies = row->copies,
                     .choosable = true,
                     .unheld = false});
  }
  return shown;
}

std::optional<CardShopRow> currentCardShopRow(const session::CardShop& shop,
                                              const CardShopMenu& menu) {
  const std::vector<CardShopRow> shown = cardShopRows(shop, menu);
  const auto at = static_cast<std::size_t>(menu.list.index());
  return at < shown.size() ? std::optional{shown[at]} : std::nullopt;
}

screens::ScreenSettings cardShopSettings(const session::CardShop& shop,
                                         const assets::DigimonTable* species,
                                         const CardShopMenu& menu) {
  const std::vector<CardShopRow> shown = cardShopRows(shop, menu);
  screens::ScreenSettings out = menuSettings(shop, species, menu, shown.size());
  addRows(out, shop, species, menu, shown);
  if (menu.kind == CardShopKind::Pack) {
    addPacks(out, shop, menu);
  }
  if (menu.picked && menu.phase == CardShopPhase::Amount) {
    addAmountBox(out, shop, species, menu);
  }
  return out;
}

} // namespace dwe::app
