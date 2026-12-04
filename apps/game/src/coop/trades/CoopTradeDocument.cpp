// The trade document (packages/content/packs/game/ui/coop_trade): the ask, the bag, both offers
// and both confirmations, as CoopTrades publishes them.
#include <dwe/screens/bag_view.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/inventory_adapter.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "coop/trades/CoopTradeSteps.hpp"
#include "coop/trades/CoopTrades.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

namespace coop = game::coop;

namespace {

std::string_view phaseName(const coop::TradeParty& party) {
  if (!party.state()) {
    return "asking";
  }
  switch (party.state()->phase) {
  case coop::TradePhase::Asked:
    return party.side() == 1U ? "invited" : "asking";
  case coop::TradePhase::Open:
    return "open";
  case coop::TradePhase::Executing:
    return "executing";
  }
  return "open";
}

std::int32_t offered(std::span<const coop::TradeItem> offer, std::string_view item) {
  const auto found = std::ranges::find(offer, item, &coop::TradeItem::item);
  return found == offer.end() ? 0 : found->count;
}

void publishLabel(screens::ScreenSettings& settings, const CoopPeerLabel& label) {
  settings.push_back({.name = "coop_trade.other.name", .value = label.name});
  settings.push_back({.name = "coop_trade.other.name_key", .value = label.key});
  settings.push_back(
      {.name = "coop_trade.other.number", .value = static_cast<double>(label.number)});
}

// An item of a list the document shows: its id, name, count, colour and icon.
void publishItem(screens::ScreenSettings& settings, std::string_view list, std::size_t index,
                 const assets::ItemEntry* entry, std::string_view id, std::int32_t count,
                 const screens::NameKeys& names) {
  settings.push_back({.name = screens::listEntryName(list, index, "id"), .value = std::string{id}});
  settings.push_back(
      {.name = screens::listEntryName(list, index, "name_key"), .value = names.item(id)});
  settings.push_back(
      {.name = screens::listEntryName(list, index, "count"), .value = static_cast<double>(count)});
  settings.push_back({.name = screens::listEntryName(list, index, "item_color"),
                      .value = static_cast<double>(entry != nullptr ? entry->itemColor : 255)});
  const auto icon = entry != nullptr ? screens::itemIconOf(*entry) : std::nullopt;
  settings.push_back({.name = screens::listEntryName(list, index, "icon"),
                      .value = icon ? icon->image : std::string{}});
  settings.push_back({.name = screens::listEntryName(list, index, "icon_rect"),
                      .value = icon ? icon->rect : std::string{}});
}

const assets::ItemEntry* entryOf(const session::InventoryAdapter* inventory, std::string_view id) {
  if (inventory == nullptr) {
    return nullptr;
  }
  const auto handle = inventory->items().handleOf(id);
  return handle ? &inventory->items().at(*handle) : nullptr;
}

// The bag's items the document lists, each with what is left, what is on the table and whether it
// can be traded; returns how many.
std::size_t publishBag(screens::ScreenSettings& settings,
                       const session::InventoryAdapter& inventory,
                       std::span<const coop::TradeItem> own, const screens::NameKeys& names) {
  std::size_t listed = 0;
  std::vector<std::string> seen;
  for (const auto& stack : inventory.inventory().slots()) {
    if (!stack || stack->count <= 0) {
      continue;
    }
    const assets::ItemEntry& entry = inventory.items().at(stack->item);
    if (std::ranges::contains(seen, entry.id)) {
      continue;
    }
    seen.push_back(entry.id);
    const std::int32_t total = inventory.inventory().totalOf(stack->item);
    const std::int32_t onTable = offered(own, entry.id);
    publishItem(settings, "coop_trade.bag", listed, &entry, entry.id, total - onTable, names);
    settings.push_back({.name = screens::listEntryName("coop_trade.bag", listed, "offered"),
                        .value = static_cast<double>(onTable)});
    settings.push_back({.name = screens::listEntryName("coop_trade.bag", listed, "tradeable"),
                        .value = tradeable(inventory, entry.id)});
    ++listed;
  }
  return listed;
}

} // namespace

namespace trade_steps {

void hideDocument(CoopTradeState& s) {
  if (!s.documentShown) {
    return;
  }
  s.documentShown = false;
  s.ui->setSetting("coop_trade.shown", false);
  s.ui->hide(CoopTradeDocument);
}

void publish(CoopTradeState& s, const PlaySession& play, const LabelOf& labelOf) {
  if (!s.party || (!s.party->state() && !s.party->asking())) {
    hideDocument(s);
    return;
  }
  const auto& state = s.party->state();
  const auto side = s.party->side();
  const coop::PlayerId other = state && side ? state->players[1 - *side]
                                             : s.party->askingWhom().value_or(coop::HostPlayerId);
  s.lastOther = other;
  const bool free = !play.coopBattleBlocked() && !play.heldForCoopBattle() &&
                    (s.documentShown || !s.ui->capturesInput());
  if (!free) {
    // An ask for this player waits until it can see it; the HUD tells it once.
    if (state && state->phase == coop::TradePhase::Asked && side == 1U &&
        s.invitedNotice != state->trade) {
      s.invitedNotice = state->trade;
      s.notice = CoopTradeNotice{.key = "coop_trade.notice.invited", .player = other};
    }
    hideDocument(s);
    return;
  }
  const session::InventoryAdapter* inventory = play.coopInventory();
  const screens::NameKeys names = play.coopNameKeys();
  screens::ScreenSettings settings{
      {.name = "coop_trade.shown", .value = true},
      {.name = "coop_trade.phase", .value = std::string{phaseName(*s.party)}},
  };
  publishLabel(settings, labelOf ? labelOf(other) : CoopPeerLabel{});
  const std::vector<coop::TradeItem>& own = s.party->ownOffer();
  const std::size_t listed =
      inventory != nullptr ? publishBag(settings, *inventory, own, names) : 0;
  settings.push_back({.name = "coop_trade.bag_count", .value = static_cast<double>(listed)});
  const auto publishOffer = [&](std::string_view list, std::span<const coop::TradeItem> offer) {
    for (std::size_t index = 0; index < offer.size(); ++index) {
      publishItem(settings, list, index, entryOf(inventory, offer[index].item), offer[index].item,
                  offer[index].count, names);
    }
    settings.push_back(
        {.name = std::string{list} + "_count", .value = static_cast<double>(offer.size())});
  };
  publishOffer("coop_trade.own", own);
  const std::vector<coop::TradeItem> none;
  publishOffer("coop_trade.their", state && side ? state->offers[1 - *side] : none);
  settings.push_back(
      {.name = "coop_trade.own_confirmed", .value = state && side && state->confirmed[*side]});
  settings.push_back({.name = "coop_trade.their_confirmed",
                      .value = state && side && state->confirmed[1 - *side]});
  settings.push_back({.name = "coop_trade.can_confirm", .value = s.party->canConfirm()});
  screens::publish(*s.ui, settings, CoopTradeRevisionSetting);
  if (!s.documentShown || !s.ui->isVisible(CoopTradeDocument)) {
    s.ui->show(CoopTradeDocument, true);
    s.documentShown = true;
  }
}

} // namespace trade_steps
} // namespace dwe::app
