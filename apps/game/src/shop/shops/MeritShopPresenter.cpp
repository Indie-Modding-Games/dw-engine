#include "MeritShopPresenter.hpp"

#include <dwe/localization/catalog.hpp>
#include <dwe/screens/bag_view.hpp>
#include <dwe/screens/name_keys.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace dwe::app {
namespace {

using Phase = MeritShopPhase;

constexpr std::string_view RowList = "merit_shop.row";
// showMapheadSelection(1, 0xfd, 3, ...): show a card, use the points, leave.
constexpr std::int32_t MainChoices = 3;
// showMapheadSelection(2 or 3, 0xfd, 2, ...): yes and cancel.
constexpr std::int32_t YesNoChoices = 2;
// The player's slot of the name table (script_value.c: getSpeakerName, speaker 0xFD).
constexpr std::size_t PlayerNameSlot = 0;

bool choosing(Phase phase) {
  return phase == Phase::Choice || phase == Phase::CardChoice || phase == Phase::ItemChoice;
}

bool cardPhase(Phase phase) {
  return phase == Phase::CardList || phase == Phase::CardWorth || phase == Phase::CardChoice;
}

bool itemPhase(Phase phase) {
  return phase == Phase::ItemList || phase == Phase::ItemChoice;
}

std::string playerName(const session::GameSession* session) {
  if (session != nullptr) {
    if (const std::string& name = session->names().tamer; !name.empty()) {
      return name;
    }
  }
  return localization::tr(screens::mainLabelKey(screens::SpeciesNamesBlock, PlayerNameSlot));
}

std::int32_t lineOf(const session::MeritShop& shop, const MeritShopVisit& visit) {
  const session::MeritShopLines& lines = shop.rules().lines;
  switch (visit.phase) {
  case Phase::Choice:
    return lines.choices;
  case Phase::CardList:
    return lines.cardPrompt;
  case Phase::CardWorth:
    return visit.card ? shop.worthLine(*visit.card) : lines.cardPrompt;
  case Phase::CardChoice:
    return lines.giveCard;
  case Phase::ItemList:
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
  std::string icon;
  std::string iconRect;
};

void addRow(screens::ScreenSettings& out, std::size_t slot, ListRow row) {
  out.push_back(
      {.name = screens::listEntryName(RowList, slot, "name"), .value = std::move(row.name)});
  out.push_back({.name = screens::listEntryName(RowList, slot, "value"), .value = row.value});
  out.push_back({.name = screens::listEntryName(RowList, slot, "rarity"), .value = row.rarity});
  out.push_back({.name = screens::listEntryName(RowList, slot, "stuck"), .value = row.stuck});
  out.push_back(
      {.name = screens::listEntryName(RowList, slot, "icon"), .value = std::move(row.icon)});
  out.push_back({.name = screens::listEntryName(RowList, slot, "icon_rect"),
                 .value = std::move(row.iconRect)});
}

ListRow cardRow(const session::MeritShop& shop, const screens::NameKeys& names,
                const std::optional<game::inventory::CardSaleRow>& row) {
  const assets::CardEntry* entry = row ? shop.cards().table().find(row->card) : nullptr;
  return {.name = entry != nullptr ? names.species(entry->digimon) : std::string{},
          .value = static_cast<double>(row ? row->copies : 0),
          .rarity = static_cast<double>(entry != nullptr ? entry->rarity : -1)};
}

void addCardRows(screens::ScreenSettings& out, const session::MeritShop& shop,
                 const screens::NameKeys& names, const MeritShopVisit& visit) {
  const auto rows = shop.cardRows();
  out.push_back({.name = "merit_shop.total", .value = static_cast<double>(rows.size())});
  for (std::int32_t i = 0; i < DiscardVisibleRows; ++i) {
    const auto at = static_cast<std::size_t>(visit.list.top + i);
    addRow(out, static_cast<std::size_t>(i),
           cardRow(shop, names, at < rows.size() ? rows[at] : std::nullopt));
  }
}

ListRow itemRow(const session::MeritShop& shop, const screens::NameKeys& names,
                const game::inventory::MeritOffer* offer) {
  if (offer == nullptr) {
    return {};
  }
  const std::optional<screens::ItemIconView> icon =
      screens::itemIconOf(shop.items().at(offer->item));
  // calculateItemMenuStrings: an item the player cannot take is red (colour 3).
  return {.name = names.item(offer->item),
          .value = static_cast<double>(offer->price),
          .stuck = !offer->buyable,
          .icon = icon ? icon->image : std::string{},
          .iconRect = icon ? icon->rect : std::string{}};
}

void addItemRows(screens::ScreenSettings& out, const session::MeritShop& shop,
                 const screens::NameKeys& names, const MeritShopVisit& visit) {
  const auto offers = shop.itemOffers();
  out.push_back({.name = "merit_shop.total", .value = static_cast<double>(offers.size())});
  for (std::int32_t i = 0; i < DiscardVisibleRows; ++i) {
    const auto at = static_cast<std::size_t>(visit.list.top + i);
    addRow(out, static_cast<std::size_t>(i),
           itemRow(shop, names, at < offers.size() ? &offers[at] : nullptr));
  }
}

} // namespace

std::string_view meritShopPhaseName(MeritShopPhase phase) {
  constexpr std::array<std::string_view, 8> Names{"closed",    "greeting",   "choice",
                                                  "card_list", "card_worth", "card_choice",
                                                  "item_list", "item_choice"};
  const auto at = static_cast<std::size_t>(std::to_underlying(phase));
  return at < Names.size() ? Names.at(at) : "?";
}

std::int32_t meritShopChoiceCount(MeritShopPhase phase) {
  return phase == Phase::Choice ? MainChoices : YesNoChoices;
}

std::int32_t meritShopRowCount(const session::MeritShop& shop, const MeritShopVisit& visit) {
  if (visit.phase == Phase::CardList) {
    return static_cast<std::int32_t>(shop.cardRows().size());
  }
  return static_cast<std::int32_t>(shop.itemOffers().size());
}

screens::ScreenSettings meritShopSettings(const MeritShopView& view, const MeritShopVisit& visit) {
  const session::MeritShop& shop = view.shop;
  const screens::NameKeys names{view.species, &shop.items(), nullptr};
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
      {.name = "merit_shop.player", .value = player ? playerName(view.session) : std::string{}},
      {.name = "merit_shop.line_key", .value = shop.lineKey(lineOf(shop, visit))},
      {.name = "merit_shop.shopvar", .value = static_cast<double>(visit.worth)},
      {.name = "merit_shop.choice", .value = static_cast<double>(visit.choice)},
      // createShopBitsBox(0) at state 3, closed with the visit at state 6.
      {.name = "merit_shop.points_shown", .value = visit.phase != Phase::Greeting},
      {.name = "merit_shop.points_key", .value = shop.pointsKey()},
      {.name = "merit_shop.points", .value = static_cast<double>(shop.merit())},
      {.name = "merit_shop.top", .value = static_cast<double>(visit.list.top)},
      {.name = "merit_shop.cursor", .value = static_cast<double>(visit.list.cursor)},
  };
  if (cards) {
    addCardRows(out, shop, names, visit);
  } else if (items) {
    addItemRows(out, shop, names, visit);
  }
  return out;
}

} // namespace dwe::app
