#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/coop/trade.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "coop/trades/CoopTradeBag.hpp"

namespace dwe::app {

enum class CoopTradeRole : std::uint8_t { None, Host, Guest };

// A notice for the co-op HUD: its text key and the player it names.
struct CoopTradeNotice {
  std::string key;
  game::coop::PlayerId player = game::coop::HostPlayerId;
};

// What CoopTrades keeps between ticks (CoopTrades.cpp).
struct CoopTradeState {
  ui::Ui* ui = nullptr;
  CoopTradeRole role = CoopTradeRole::None;
  game::coop::TradeBroker broker;
  std::vector<game::coop::TradePlace> world;
  std::optional<game::coop::TradeParty> party;
  InventoryTradeBag bag{};
  // This player's own messages for the host's broker, sent on the next tick, and the host's mails
  // for the other players.
  std::vector<game::coop::Message> ownOut;
  std::vector<game::coop::TradeMail> outbox;
  // The other player of the trade on screen, which the notices name.
  std::optional<game::coop::PlayerId> lastOther;
  std::optional<CoopTradeNotice> notice;
  // The trade whose ask was told while the player could not see it.
  std::optional<std::uint32_t> invitedNotice;
  bool documentShown = false;
  // The trade action was pressed and waits for the frame's askNearest.
  bool askPressed = false;
};

} // namespace dwe::app
