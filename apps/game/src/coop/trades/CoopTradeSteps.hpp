#pragma once

#include <CoopProtocol.hpp>
#include <dwe/game/coop/trade.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "coop/bridge/CoopPeerSet.hpp"
#include "coop/hud/CoopHud.hpp"
#include "coop/trades/CoopTradeState.hpp"

namespace dwe::app {

class PlaySession;

// The steps of CoopTrades over its state: the document (CoopTradeDocument.cpp), the mail between
// the players' sides and the host's broker (CoopTradeMail.cpp) and the offer on the table
// (CoopTradeCommands.cpp).
namespace trade_steps {

using LabelOf = std::function<CoopPeerLabel(game::coop::PlayerId)>;

void publish(CoopTradeState& s, const PlaySession& play, const LabelOf& labelOf);
void hideDocument(CoopTradeState& s);

// This player's own message, for the host's broker on the next tick.
void fromParty(CoopTradeState& s, std::optional<game::coop::Message> message);
// The broker's mails: the host's own side answers at once, the others' wait for the flush.
void deliver(CoopTradeState& s, std::vector<game::coop::TradeMail> mails);
// The links' trade messages: to the broker on the host, to this player's side on a guest.
void receive(CoopTradeState& s, std::span<const CoopBridgePeer> links);
// Sends this player's own messages and the host's mails over the links.
void flush(CoopTradeState& s, std::span<const CoopBridgePeer> links);

// One more (`step` 1) or one less (-1) of the bag's `item` on the table.
void changeOffer(CoopTradeState& s, std::string_view item, std::int32_t step);

} // namespace trade_steps
} // namespace dwe::app
