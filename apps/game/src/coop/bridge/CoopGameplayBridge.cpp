#include "coop/bridge/CoopGameplayBridge.hpp"

#include <iterator>
#include <utility>
#include <variant>

namespace dwe::app {

namespace coop = game::coop;

namespace {

void route(CoopBridgeInbox& inbox, coop::Message message) {
  const coop::MessageFeature feature = coop::featureOf(message);
  if (feature == coop::MessageFeature::Link) {
    ++inbox.ignored;
    return;
  }
  inbox.queues.at(std::to_underlying(feature)).push_back(std::move(message));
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

std::optional<coop::Message> CoopGameplayBridge::receive(coop::MessageFeature feature) {
  return popFront(inbox_.queues.at(std::to_underlying(feature)));
}

std::vector<coop::Message> CoopGameplayBridge::drain(coop::MessageFeature feature) {
  std::deque<coop::Message>& queue = inbox_.queues.at(std::to_underlying(feature));
  std::vector<coop::Message> messages{std::make_move_iterator(queue.begin()),
                                      std::make_move_iterator(queue.end())};
  queue.clear();
  return messages;
}

} // namespace dwe::app
