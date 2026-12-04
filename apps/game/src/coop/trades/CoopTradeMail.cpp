// The trade messages between the players' sides and the host's broker (CoopTrades): the host's
// own side talks to the broker at once, the others through their links.
#include <dwe/core/log.hpp>

#include <algorithm>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/bridge/CoopGameplayBridge.hpp"
#include "coop/trades/CoopTradeSteps.hpp"
#include "coop/trades/CoopTrades.hpp"

namespace dwe::app {

namespace coop = game::coop;

namespace {

// A player's trade message to the host's broker (the host's own, or one from the link).
void toBroker(CoopTradeState& s, coop::PlayerId from, const coop::Message& message) {
  trade_steps::deliver(s, s.broker.receive(from, message, s.world));
}

void receiveAsGuest(CoopTradeState& s, const coop::Message& message) {
  for (coop::Message& reply : s.party->receive(message, s.bag)) {
    trade_steps::fromParty(s, std::move(reply));
  }
}

} // namespace

void sendOverLink(std::span<const CoopBridgePeer> links, coop::PlayerId to,
                  const coop::Message& message, std::string_view what) {
  const auto link =
      std::ranges::find_if(links, [&](const CoopBridgePeer& each) { return each.id == to; });
  if (link == links.end()) {
    core::logWarning("coop: no link to player {} for a {} message", to, what);
  } else if (auto sent = link->bridge->send(message); !sent) {
    core::logWarning("coop: could not send a {} message: {}", what, sent.error().message);
  }
}

namespace trade_steps {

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

void fromParty(CoopTradeState& s, std::optional<coop::Message> message) {
  if (message) {
    s.ownOut.push_back(std::move(*message));
  }
}

void receive(CoopTradeState& s, std::span<const CoopBridgePeer> links) {
  for (const CoopBridgePeer& link : links) {
    while (auto message = link.bridge->receive(coop::MessageFeature::Trades)) {
      if (s.role == CoopTradeRole::Host) {
        // A guest speaks for itself only: the link says who sent it.
        toBroker(s, link.id, *message);
      } else {
        receiveAsGuest(s, *message);
      }
    }
  }
}

void flush(CoopTradeState& s, std::span<const CoopBridgePeer> links) {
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

} // namespace trade_steps
} // namespace dwe::app
