// The item trades between players of a co-op game (#360; apps/docs/architecture/multiplayer.md,
// "Item trades"): an engine addition, the original has no online play.
#include "coop/trades/CoopTrades.hpp"

#include <dwe/core/log.hpp>
#include <dwe/screens/bag_view.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/inventory_adapter.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

#include "coop/bridge/CoopGameplayBridge.hpp"
#include "field/scene/FieldParts.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

namespace coop = game::coop;

namespace {

// The text key of a closed trade's notice: the player it names is `by`, or this player itself.
std::string noticeKey(coop::TradeOutcome outcome, bool self) {
  switch (outcome) {
  case coop::TradeOutcome::Done:
    return "coop_trade.notice.done";
  case coop::TradeOutcome::Refused:
    return "coop_trade.notice.refused";
  case coop::TradeOutcome::Cancelled:
    return self ? "coop_trade.notice.cancelled_self" : "coop_trade.notice.cancelled";
  case coop::TradeOutcome::Left:
    return "coop_trade.notice.left";
  case coop::TradeOutcome::Busy:
    return self ? "coop_trade.notice.busy_self" : "coop_trade.notice.busy";
  case coop::TradeOutcome::Apart:
    return "coop_trade.notice.apart";
  case coop::TradeOutcome::Missing:
    return self ? "coop_trade.notice.missing_self" : "coop_trade.notice.missing";
  case coop::TradeOutcome::Untradeable:
    return self ? "coop_trade.notice.untradeable_self" : "coop_trade.notice.untradeable";
  case coop::TradeOutcome::NoRoom:
    return self ? "coop_trade.notice.no_room_self" : "coop_trade.notice.no_room";
  }
  return "coop_trade.notice.cancelled";
}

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

void hideDocument(CoopTradeState& s) {
  if (!s.documentShown) {
    return;
  }
  s.documentShown = false;
  s.ui->setSetting("coop_trade.shown", false);
  s.ui->hide(CoopTradeDocument);
}

void noticeOf(CoopTradeState& s, const coop::TradeClosed& closed) {
  const bool self = s.party && closed.by == s.party->self();
  core::logInfo("coop: trade {} closed: {} (player {})", closed.trade,
                noticeKey(closed.outcome, self), closed.by);
  // A notice names the other player of the trade; its text says when it is about this one.
  s.notice = CoopTradeNotice{.key = noticeKey(closed.outcome, self),
                             .player = self || closed.outcome == coop::TradeOutcome::Done
                                           ? s.lastOther.value_or(closed.by)
                                           : closed.by};
}

void toBroker(CoopTradeState& s, coop::PlayerId from, const coop::Message& message);

void deliver(CoopTradeState& s, std::vector<coop::TradeMail> mails) {
  for (coop::TradeMail& mail : mails) {
    if (s.party && mail.to == s.party->self()) {
      // The host's own side: its replies go straight back to the broker.
      for (const coop::Message& reply : s.party->receive(mail.message, s.bag)) {
        toBroker(s, mail.to, reply);
      }
    } else {
      s.outbox.push_back(std::move(mail));
    }
  }
}

// A player's trade message to the host's broker (the host's own, or one from the link).
void toBroker(CoopTradeState& s, coop::PlayerId from, const coop::Message& message) {
  deliver(s, s.broker.receive(from, message, s.world));
}

void fromParty(CoopTradeState& s, std::optional<coop::Message> message) {
  if (message) {
    s.ownOut.push_back(std::move(*message));
  }
}

void receiveAsGuest(CoopTradeState& s, const coop::Message& message) {
  for (coop::Message& reply : s.party->receive(message, s.bag)) {
    fromParty(s, std::move(reply));
  }
}

void receive(CoopTradeState& s, std::span<const CoopTradeLink> links) {
  for (const CoopTradeLink& link : links) {
    while (auto message = link.bridge->receiveTrade()) {
      if (s.role == CoopTradeRole::Host) {
        // A guest speaks for itself only: the link says who sent it.
        toBroker(s, link.player, *message);
      } else {
        receiveAsGuest(s, *message);
      }
    }
  }
}

void flush(CoopTradeState& s, std::span<const CoopTradeLink> links) {
  const auto send = [&](coop::PlayerId to, const coop::Message& message) {
    sendOverLink(links, to, message, "trade");
  };
  for (const coop::Message& message : std::exchange(s.ownOut, {})) {
    if (s.role == CoopTradeRole::Host) {
      toBroker(s, s.party->self(), message);
    } else {
      send(coop::HostPlayerId, message);
    }
  }
  for (const coop::TradeMail& mail : std::exchange(s.outbox, {})) {
    send(mail.to, mail.message);
  }
}

void changeOffer(CoopTradeState& s, std::string_view item, std::int32_t step) {
  const session::InventoryAdapter* inventory = s.bag.inventory();
  if (!s.party || !s.party->state() || inventory == nullptr) {
    return;
  }
  std::vector<coop::TradeItem> offer = s.party->ownOffer();
  auto found = std::ranges::find(offer, item, &coop::TradeItem::item);
  const std::int32_t now = found == offer.end() ? 0 : found->count;
  const auto handle = inventory->items().handleOf(item);
  const std::int32_t held = handle ? inventory->inventory().totalOf(*handle) : 0;
  // Only what the bag holds and lets go of goes on the table.
  const std::int32_t next =
      std::clamp(now + step, 0, std::min<std::int32_t>(held, coop::MaxTradeCount));
  if (next == now || (step > 0 && !tradeable(*inventory, item))) {
    return;
  }
  if (next == 0) {
    offer.erase(found);
  } else if (found != offer.end()) {
    found->count = static_cast<std::uint16_t>(next);
  } else if (offer.size() < coop::MaxTradeItems) {
    offer.push_back({.item = std::string{item}, .count = static_cast<std::uint16_t>(next)});
  } else {
    return;
  }
  fromParty(s, s.party->offer(std::move(offer)));
}

std::optional<coop::PlayerId> nearest(const CoopTradeState& s, const PlaySession& play) {
  const FieldFeature& scene = play.scene();
  const auto own = scene.field().player();
  const CoopViews& views = scene.parts().coop.coopViews;
  std::optional<coop::PlayerId> best;
  float bestDistance = CoopTradeReach;
  for (const game::field::PlayerId id : views.coopPlayers()) {
    if (s.party && id == s.party->self()) {
      continue;
    }
    const auto pose = views.coopDrawnPose(id);
    if (!pose) {
      continue;
    }
    const float distance =
        std::hypot(pose->position.x - own.position.x, pose->position.z - own.position.z);
    if (distance <= bestDistance) {
      bestDistance = distance;
      best = id;
    }
  }
  return best;
}

void publish(CoopTradeState& s, const PlaySession& play, const CoopTrades::LabelOf& labelOf) {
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

} // namespace

void sendOverLink(std::span<const CoopTradeLink> links, coop::PlayerId to,
                  const coop::Message& message, std::string_view what) {
  const auto link =
      std::ranges::find_if(links, [&](const CoopTradeLink& each) { return each.player == to; });
  if (link == links.end()) {
    core::logWarning("coop: no link to player {} for a {} message", to, what);
  } else if (auto sent = link->bridge->send(message); !sent) {
    core::logWarning("coop: could not send a {} message: {}", what, sent.error().message);
  }
}

void CoopTrades::tick(PlaySession& play, std::span<const CoopTradeLink> links, Role role,
                      coop::PlayerId self, std::span<const coop::TradePlace> world,
                      const LabelOf& labelOf) {
  CoopTradeState& s = state_;
  if (role == Role::None || links.empty()) {
    if (s.role != Role::None) {
      reset();
    }
    return;
  }
  s.role = role;
  s.world.assign(world.begin(), world.end());
  if (!s.party || s.party->self() != self) {
    s.party.emplace(self);
  }
  s.bag.attach(play.coopInventory());
  receive(s, links);
  // A battle of this player's own (a guest's solo one, or one it watches) calls its trade off.
  const bool battling = play.battleScreen().active() || play.heldForCoopBattle();
  if (battling && s.party->state() && s.party->state()->phase != coop::TradePhase::Executing) {
    fromParty(s, s.party->cancel());
  }
  if (s.role == Role::Host) {
    deliver(s, s.broker.tick(s.world));
  }
  flush(s, links);
  if (auto closed = s.party->takeClosed()) {
    noticeOf(s, *closed);
  }
  publish(s, play, labelOf);
}

bool CoopTrades::handle(const ui::UiCommand& command) {
  CoopTradeState& s = state_;
  const std::string_view name = command.name;
  if (name != CoopTradeAnswerCommand && name != CoopTradeAddCommand &&
      name != CoopTradeTakeCommand && name != CoopTradeConfirmCommand &&
      name != CoopTradeCancelCommand) {
    return false;
  }
  if (!s.party) {
    return true;
  }
  const bool yes = std::holds_alternative<bool>(command.value) && std::get<bool>(command.value);
  const auto* item = std::get_if<std::string>(&command.value);
  if (name == CoopTradeAnswerCommand) {
    fromParty(s, s.party->answer(yes));
  } else if (name == CoopTradeConfirmCommand) {
    fromParty(s, s.party->confirm(yes));
  } else if (name == CoopTradeCancelCommand) {
    fromParty(s, s.party->cancel());
  } else if (item != nullptr) {
    changeOffer(s, *item, name == CoopTradeAddCommand ? 1 : -1);
  }
  return true;
}

void CoopTrades::press(const input::InputState& input, const PlaySession& play) {
  const CoopTradeState& s = state_;
  if (!s.party || s.role == Role::None || !input.wasPressed(CoopTradeAction) ||
      !play.fieldRunning()) {
    return;
  }
  if (s.party->state() || s.party->asking()) {
    return;
  }
  // Who is near is read where the frame draws the players (askNearest), as the tag's hint is.
  state_.askPressed = true;
}

bool CoopTrades::askNearest(const PlaySession& play, coop::PlayerId tagged) {
  CoopTradeState& s = state_;
  const bool free = s.party && !s.party->state() && !s.party->asking() && play.fieldRunning();
  const auto with = free ? nearest(s, play) : std::nullopt;
  if (std::exchange(s.askPressed, false) && free) {
    if (with) {
      fromParty(s, s.party->ask(*with));
      return false;
    }
    s.notice = Notice{.key = "coop_trade.notice.no_one_near", .player = s.party->self()};
  }
  return with == tagged;
}

void CoopTrades::playerLeft(coop::PlayerId player) {
  CoopTradeState& s = state_;
  if (s.role != Role::Host) {
    return;
  }
  std::erase_if(s.world, [&](const coop::TradePlace& place) { return place.player == player; });
  deliver(s, s.broker.leave(player));
  std::erase_if(s.outbox, [&](const coop::TradeMail& mail) { return mail.to == player; });
  if (!s.party) {
    return;
  }
  if (auto closed = s.party->takeClosed()) {
    noticeOf(s, *closed);
  }
}

void CoopTrades::hostLeft() {
  CoopTradeState& s = state_;
  if (s.party) {
    s.party->hostLeft();
    static_cast<void>(s.party->takeClosed());
  }
  s.ownOut.clear();
  hideDocument(s);
}

void CoopTrades::reset() {
  CoopTradeState& s = state_;
  s.role = Role::None;
  s.broker = {};
  s.world.clear();
  s.party.reset();
  s.bag.attach(nullptr);
  s.outbox.clear();
  s.ownOut.clear();
  s.invitedNotice.reset();
  s.askPressed = false;
  hideDocument(s);
}

std::optional<CoopTrades::Notice> CoopTrades::takeNotice() {
  return std::exchange(state_.notice, std::nullopt);
}

const std::optional<coop::TradeParty>& CoopTrades::party() const {
  return state_.party;
}

} // namespace dwe::app
