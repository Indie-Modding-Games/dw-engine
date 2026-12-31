// The trade document's commands (CoopTrades::routes): the answer to an ask, the offer on the
// table, the confirmation and calling the trade off.
#include <InventoryAdapter.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/trades/CoopTradeSteps.hpp"
#include "coop/trades/CoopTrades.hpp"

namespace dwe::app {

namespace coop = game::coop;

bool CoopTrades::trading() const {
  return state_.party.has_value();
}

void CoopTrades::ask() {
  if (state_.party->state() || state_.party->asking()) {
    return;
  }
  // Who is near is read where the frame draws the players (askNearest), as the tag's hint is.
  state_.askPressed = true;
}

void CoopTrades::answer(bool yes) {
  trade_steps::fromParty(state_, state_.party->answer(yes));
}

void CoopTrades::confirm(bool yes) {
  trade_steps::fromParty(state_, state_.party->confirm(yes));
}

void CoopTrades::cancel() {
  trade_steps::fromParty(state_, state_.party->cancel());
}

void CoopTrades::add(const std::string& item) {
  trade_steps::changeOffer(state_, item, 1);
}

void CoopTrades::takeBack(const std::string& item) {
  trade_steps::changeOffer(state_, item, -1);
}

namespace trade_steps {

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

} // namespace trade_steps
} // namespace dwe::app
