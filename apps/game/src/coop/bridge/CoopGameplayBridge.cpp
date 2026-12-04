#include "coop/bridge/CoopGameplayBridge.hpp"

#include <utility>
#include <variant>

namespace dwe::app {

namespace coop = game::coop;

namespace {

template <class... Bodies>
bool holdsAny(const coop::Message& message) {
  return (std::holds_alternative<Bodies>(message) || ...);
}

bool isSyncMessage(const coop::Message& message) {
  return holdsAny<coop::SyncWatch, coop::SyncReport>(message);
}

bool isTrainingMessage(const coop::Message& message) {
  return holdsAny<coop::WorldClock, coop::TrainingStatus, coop::TrainingAsk, coop::TrainingAnswer,
                  coop::TrainingReport, coop::TrainingTable>(message);
}

bool isWorldMessage(const coop::Message& message) {
  return holdsAny<coop::PlayerState, coop::PlayerCorrection, coop::Roster, coop::PartnerForm,
                  coop::WorldAsk, coop::WorldChange, coop::WorldSync, coop::MapEdits,
                  coop::LeadNpcs, coop::NpcsGone, coop::GroundTaken, coop::LeadBattle,
                  coop::TravelAsk, coop::GroundItems, coop::ItemClaim, coop::ClaimAnswer,
                  coop::PoopPiles, coop::PileAsk, coop::PileAnswer>(message);
}

bool isBattleMessage(const coop::Message& message) {
  return holdsAny<coop::BattleAsk, coop::BattleBegin, coop::BattleRefused, coop::BattleFrame,
                  coop::BattleAction, coop::BattleOffer, coop::BattleEnd>(message);
}

bool isTradeMessage(const coop::Message& message) {
  return holdsAny<coop::TradeAsk, coop::TradeAnswer, coop::TradeOffer, coop::TradeConfirm,
                  coop::TradeCancel, coop::TradeState, coop::TradePrepare, coop::TradeCommit,
                  coop::TradeRevert, coop::TradeReply, coop::TradeClosed>(message);
}

bool isDuelMessage(const coop::Message& message) {
  return holdsAny<coop::DuelAsk, coop::DuelAnswer, coop::DuelCancel, coop::DuelState,
                  coop::DuelClosed>(message);
}

void route(CoopBridgeInbox& inbox, coop::Message message) {
  if (isSyncMessage(message)) {
    inbox.sync.push_back(std::move(message));
  } else if (isTrainingMessage(message)) {
    inbox.training.push_back(std::move(message));
  } else if (std::holds_alternative<coop::EventStatus>(message)) {
    inbox.events.push_back(std::move(message));
  } else if (isWorldMessage(message)) {
    inbox.world.push_back(std::move(message));
  } else if (isBattleMessage(message)) {
    inbox.battles.push_back(std::move(message));
  } else if (isTradeMessage(message)) {
    inbox.trades.push_back(std::move(message));
  } else if (isDuelMessage(message)) {
    inbox.duels.push_back(std::move(message));
  } else {
    ++inbox.ignored;
  }
}

std::optional<coop::Message> popFront(std::deque<coop::Message>& queue) {
  if (queue.empty()) {
    return std::nullopt;
  }
  coop::Message message = std::move(queue.front());
  queue.pop_front();
  return message;
}

} // namespace

void CoopGameplayBridge::poll(net::Millis now) {
  hostView_.polled(now);
  link_->poll(now);
  remoteController_->setNow(now);
  while (auto message = link_->receive()) {
    if (const auto* commands = std::get_if<coop::Commands>(&*message)) {
      (void)inbox_.commandWatch.observe(commands->sequence);
      (void)remoteController_->receive(*commands, now);
      continue;
    }
    // The host relays a lead's NPCs to the others on its map (a world message); a guest shows them.
    const bool relayed = std::holds_alternative<coop::LeadNpcs>(*message) &&
                         link_->localPlayer() == coop::HostPlayerId;
    if (relayed || !hostView_.receive(*message, now)) {
      route(inbox_, std::move(*message));
    }
  }
}

core::Result<void> CoopGameplayBridge::sendLocalField(const PlayerCommands& commands) {
  auto networkCommand = toCoopCommand(commands);
  if (!networkCommand) {
    return std::unexpected{networkCommand.error()};
  }
  return link_->send(coop::Message{std::move(*networkCommand)});
}

core::Result<void> CoopGameplayBridge::sendHostSnapshot(const coop::Snapshot& snapshot) {
  return link_->send(coop::Message{snapshot});
}

core::Result<void> CoopGameplayBridge::send(const coop::Message& message) {
  return link_->send(message);
}

core::Result<void> CoopGameplayBridge::sendBattle(coop::Message message) {
  return link_->send(message);
}

std::optional<coop::Message> CoopGameplayBridge::receiveBattle() {
  return popFront(inbox_.battles);
}

std::optional<coop::Message> CoopGameplayBridge::receiveTrade() {
  return popFront(inbox_.trades);
}

std::optional<coop::Message> CoopGameplayBridge::receiveDuel() {
  return popFront(inbox_.duels);
}

std::vector<coop::Message> CoopGameplayBridge::takeWorldMessages() {
  return std::exchange(inbox_.world, {});
}

std::vector<coop::Message> CoopGameplayBridge::takeSyncMessages() {
  return std::exchange(inbox_.sync, {});
}

std::vector<coop::Message> CoopGameplayBridge::takeTrainingMessages() {
  return std::exchange(inbox_.training, {});
}

std::vector<coop::Message> CoopGameplayBridge::takeEventMessages() {
  return std::exchange(inbox_.events, {});
}

} // namespace dwe::app
