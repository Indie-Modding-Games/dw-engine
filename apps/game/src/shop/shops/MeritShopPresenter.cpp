#include "MeritShopPresenter.hpp"

#include <BagView.hpp>
#include <NameKeys.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include "core/ui/PlayerName.hpp"

namespace dwe::app {
namespace {

using Phase = MeritShopPhase;

constexpr std::string_view MeritShopRowList = "merit_shop.row";
// showMapheadSelection(1, 0xfd, 3, ...): show a card, use the points, leave.
constexpr std::int32_t MainChoices = 3;
// showMapheadSelection(2 or 3, 0xfd, 2, ...): yes and cancel.
constexpr std::int32_t YesNoChoices = 2;

bool choosing(Phase phase) {
  return phase == Phase::Choice || phase == Phase::CardChoice || phase == Phase::ItemChoice;
}

bool cardPhase(Phase phase) {
  return phase == Phase::CardList || phase == Phase::CardWorth || phase == Phase::CardChoice ||
         phase == Phase::CardAmount;
}

bool itemPhase(Phase phase) {
  return phase == Phase::ItemList || phase == Phase::ItemChoice || phase == Phase::ItemAmount;
}

std::int32_t meritLineOf(const session::MeritShop& shop, const MeritShopVisit& visit) {
  const session::MeritShopLines& lines = shop.rules().lines;
  switch (visit.phase) {
  case Phase::Choice:
    return lines.choices;
  case Phase::CardList:
  case Phase::CardAmount:
    return lines.cardPrompt;
  case Phase::CardWorth:
    return visit.card ? shop.exchange().worthLine(*visit.card) : lines.cardPrompt;
  case Phase::CardChoice:
    return lines.giveCard;
  case Phase::ItemList:
  case Phase::ItemAmount:
    return lines.itemPrompt;
  case Phase::ItemChoice:
    return lines.takeItem;
  case Phase::Closed:
  case Phase::Greeting:
    break;
  }
  return lines.greeting;
}

struct ListRow {
  std::string name;
  double value = 0.0;
  double rarity = -1.0;
  bool stuck = false;
  std::string icon{};
  std::string iconRect{};
};

void addRow(screens::ScreenSettings& out, std::size_t slot, ListRow row) {
  out.push_back({.name = screens::listEntryName(MeritShopRowList, slot, "name"),
                 .value = std::move(row.name)});
  out.push_back(
      {.name = screens::listEntryName(MeritShopRowList, slot, "value"), .value = row.value});
  out.push_back(
      {.name = screens::listEntryName(MeritShopRowList, slot, "rarity"), .value = row.rarity});
  out.push_back(
      {.name = screens::listEntryName(MeritShopRowList, slot, "stuck"), .value = row.stuck});
  out.push_back({.name = screens::listEntryName(MeritShopRowList, slot, "icon"),
                 .value = std::move(row.icon)});
  out.push_back({.name = screens::listEntryName(MeritShopRowList, slot, "icon_rect"),
                 .value = std::move(row.iconRect)});
}

ListRow cardRow(const session::MeritShop& shop, const screens::NameKeys& names,
                const std::optional<game::inventory::CardSaleRow>& row) {
  const assets::CardEntry* entry = row ? shop.exchange().cards().table().find(row->card) : nullptr;
  return {.name = entry != nullptr ? names.species(entry->digimon) : std::string{},
          .value = static_cast<double>(row ? row->copies : 0),
          .rarity = static_cast<double>(entry != nullptr ? entry->rarity : -1)};
}

// The list's total, how many of its rows hold something and the rows the window shows from its
// first one: `rowAt` makes the row at an index, an empty one past the end.
template <typename RowAt>
void addListRows(screens::ScreenSettings& out, std::size_t total, std::size_t held,
                 const MeritShopVisit& visit, const RowAt& rowAt) {
  out.push_back({.name = "merit_shop.total", .value = static_cast<double>(total)});
  out.push_back({.name = "merit_shop.held", .value = static_cast<double>(held)});
  for (std::int32_t i = 0; i < DiscardVisibleRows; ++i) {
    addRow(out, static_cast<std::size_t>(i), rowAt(static_cast<std::size_t>(visit.list.top + i)));
  }
}

void addCardRows(screens::ScreenSettings& out, const session::MeritShop& shop,
                 const screens::NameKeys& names, const MeritShopVisit& visit) {
  const auto rows = shop.exchange().cardRows();
  const auto held = static_cast<std::size_t>(
      std::ranges::count_if(rows, [](const auto& row) { return row.has_value(); }));
  addListRows(out, rows.size(), held, visit, [&](std::size_t at) {
    return cardRow(shop, names, at < rows.size() ? rows[at] : std::nullopt);
  });
}

ListRow itemRow(const session::MeritShop& shop, const screens::NameKeys& names,
                const game::inventory::MeritOffer* offer) {
  if (offer == nullptr) {
    return {};
  }
  const std::optional<screens::ItemIconView> icon =
      screens::itemIconOf(shop.exchange().items().at(offer->item));
  // calculateItemMenuStrings: an item the player cannot take is red (colour 3).
  return {.name = names.item(offer->item),
          .value = static_cast<double>(offer->price),
          .stuck = !offer->buyable,
          .icon = icon ? icon->image : std::string{},
          .iconRect = icon ? icon->rect : std::string{}};
}

void addItemRows(screens::ScreenSettings& out, const session::MeritShop& shop,
                 const screens::NameKeys& names, const MeritShopVisit& visit) {
  const auto offers = shop.exchange().itemOffers();
  addListRows(out, offers.size(), offers.size(), visit, [&](std::size_t at) {
    return itemRow(shop, names, at < offers.size() ? &offers[at] : nullptr);
  });
}

// The bulk trades' box: the card's or the item's name, the count and the most.
void addAmount(screens::ScreenSettings& out, const session::MeritShop& shop,
               const screens::NameKeys& names, const MeritShopVisit& visit) {
  std::string name;
  if (visit.card) {
    const assets::CardEntry* entry = shop.exchange().cards().table().find(*visit.card);
    name = entry != nullptr ? names.species(entry->digimon) : std::string{};
  } else if (visit.item) {
    name = names.item(*visit.item);
  }
  const bool picking = visit.phase == Phase::CardAmount || visit.phase == Phase::ItemAmount;
  out.push_back({.name = "merit_shop.amount.name", .value = std::move(name)});
  out.push_back({.name = "merit_shop.amount.value",
                 .value = static_cast<double>(picking ? visit.amount.value : visit.count)});
  out.push_back(
      {.name = "merit_shop.amount.most", .value = static_cast<double>(visit.amount.most)});
}

} // namespace

std::string_view meritShopPhaseName(MeritShopPhase phase) {
  constexpr std::array<std::string_view, 10> Names{
      "closed",      "greeting",  "choice",      "card_list",   "card_worth",
      "card_choice", "item_list", "item_choice", "card_amount", "item_amount"};
  const auto at = static_cast<std::size_t>(std::to_underlying(phase));
  return at < Names.size() ? Names.at(at) : "?";
}

std::int32_t meritShopChoiceCount(MeritShopPhase phase) {
  return phase == Phase::Choice ? MainChoices : YesNoChoices;
}

std::int32_t meritShopRowCount(const session::MeritShop& shop, const MeritShopVisit& visit) {
  if (visit.phase == Phase::CardList) {
    return static_cast<std::int32_t>(shop.exchange().cardRows().size());
  }
  return static_cast<std::int32_t>(shop.exchange().itemOffers().size());
}

screens::ScreenSettings meritShopSettings(const MeritShopView& view, const MeritShopVisit& visit) {
  const session::MeritShop& shop = view.shop;
  const screens::NameKeys names{view.species, &shop.exchange().items(), nullptr};
  const bool player = choosing(visit.phase);
  const bool cards = cardPhase(visit.phase);
  const bool items = itemPhase(visit.phase);
  screens::ScreenSettings out{
      {.name = "merit_shop.phase", .value = std::string{meritShopPhaseName(visit.phase)}},
      {.name = "merit_shop.list", .value = std::string{cards ? "cards" : (items ? "items" : "")}},
      // showMapheadSelection(..., 0xfd, ...): the choices are the player's.
      {.name = "merit_shop.speaker",
       .value = player || visit.keeperSpecies.empty() ? std::string{}
                                                      : names.species(visit.keeperSpecies)},
      {.name = "merit_shop.player",
       .value = player ? playerDisplayName(view.session) : std::string{}},
      {.name = "merit_shop.line_key", .value = shop.talk().lineKey(meritLineOf(shop, visit))},
      {.name = "merit_shop.shopvar", .value = static_cast<double>(visit.worth)},
      {.name = "merit_shop.choice", .value = static_cast<double>(visit.choice)},
      // createShopBitsBox(0) at state 3, closed with the visit at state 6.
      {.name = "merit_shop.points_shown", .value = visit.phase != Phase::Greeting},
      {.name = "merit_shop.points_key", .value = shop.talk().pointsKey()},
      {.name = "merit_shop.points", .value = static_cast<double>(shop.exchange().merit())},
      {.name = "merit_shop.top", .value = static_cast<double>(visit.list.top)},
      {.name = "merit_shop.cursor", .value = static_cast<double>(visit.list.cursor)},
  };
  addAmount(out, shop, names, visit);
  if (cards) {
    addCardRows(out, shop, names, visit);
  } else if (items) {
    addItemRows(out, shop, names, visit);
  }
  return out;
}

} // namespace dwe::app
