#include <CoopLink.hpp>
#include <CoopProtocol.hpp>
#include <CoopTrade.hpp>

#include <doctest/doctest.h>

#include <array>
#include <vector>

#include "support/MessageRoundTrip.hpp"
#include "support/coop_pair.hpp"

using namespace dwe::game::coop;
using dwe::game::coop::test::roundTrip;

TEST_CASE("trade messages round trip and damaged ones are refused") {
  roundTrip(TradeAsk{.with = 3});
  roundTrip(TradeAnswer{.trade = 7, .accept = true});
  roundTrip(TradeOffer{.trade = 7,
                       .items = {{.item = "meat", .count = 3}, {.item = "disk", .count = 1}}});
  roundTrip(TradeConfirm{.trade = 7, .revision = 4, .confirmed = true});
  roundTrip(TradeCancel{7});
  roundTrip(TradeState{.trade = 7,
                       .players = {2, 0},
                       .phase = TradePhase::Executing,
                       .revision = 9,
                       .offers = {std::vector<TradeItem>{{.item = "meat", .count = 99}}, {}},
                       .confirmed = {true, true}});
  roundTrip(TradePrepare{.trade = 7, .give = {{.item = "meat", .count = 1}}, .get = {}});
  roundTrip(TradeCommit{7});
  roundTrip(TradeRevert{7});
  roundTrip(TradeReply{.trade = 7, .step = TradeStep::Applied, .check = TradeCheck::NoRoom});
  roundTrip(TradeClosed{.trade = 7, .outcome = TradeOutcome::Untradeable, .by = 3});

  const auto refused = [](const Message& message) {
    const auto decoded = decode(encode(message));
    CHECK_FALSE(decoded);
  };
  refused(TradeOffer{.trade = 7,
                     .items = {{.item = "meat", .count = 1}, {.item = "meat", .count = 2}}});
  refused(TradeOffer{.trade = 7, .items = {{.item = "meat", .count = 0}}});
  refused(
      TradeOffer{.trade = 7,
                 .items = std::vector<TradeItem>(MaxTradeItems + 1, {.item = "meat", .count = 1})});
  refused(TradeAnswer{.trade = 0, .accept = true});
  TradeState twice;
  twice.trade = 7;
  twice.players = {1, 1};
  refused(twice);
  refused(TradeAsk{.with = 9});
  CHECK_FALSE(validOffer(std::vector<TradeItem>{{.item = "", .count = 1}}));
}

TEST_CASE("trade: each message goes only the way its side may send it over the link") {
  // CoopLink.cpp (directionAllowed) refuses a kind with no rule; a real game sends every
  // trade message through it.
  test::CoopPair pair;
  CoopLink& host = pair.host();
  CoopLink& guest = pair.guest();
  pair.pump();
  REQUIRE(guest.phase() == LinkPhase::Ready);
  while (host.receive() || guest.receive()) {
  }
  const std::vector<TradeItem> items{{.item = "meat", .count = 2}};
  // A player's own moves: to the host.
  const std::array<Message, 6> toHost{
      Message{TradeAsk{.with = HostPlayerId}},
      Message{TradeAnswer{.trade = 1, .accept = true}},
      Message{TradeOffer{.trade = 1, .items = items}},
      Message{TradeConfirm{.trade = 1, .revision = 2, .confirmed = true}},
      Message{TradeCancel{.trade = 1}},
      Message{TradeReply{.trade = 1, .step = TradeStep::Applied, .check = TradeCheck::Ok}}};
  // The referee's: to the guests.
  const std::array<Message, 5> toGuest{
      Message{TradeState{.trade = 1,
                         .players = {HostPlayerId, GuestPlayerId},
                         .phase = TradePhase::Open,
                         .revision = 2,
                         .offers = {items, {}},
                         .confirmed = {true, false}}},
      Message{TradePrepare{.trade = 1, .give = items, .get = {}}}, Message{TradeCommit{.trade = 1}},
      Message{TradeRevert{.trade = 1}},
      Message{TradeClosed{.trade = 1, .outcome = TradeOutcome::Done, .by = GuestPlayerId}}};
  for (const Message& message : toGuest) {
    CHECK_FALSE(guest.send(message));
    CHECK(host.send(message));
  }
  for (const Message& message : toHost) {
    CHECK_FALSE(host.send(message));
    CHECK(guest.send(message));
  }
  // Both ends read what crossed, in order.
  pair.pump();
  std::size_t atGuest = 0;
  while (auto message = guest.receive()) {
    CHECK(*message == toGuest.at(atGuest++));
  }
  std::size_t atHost = 0;
  while (auto message = host.receive()) {
    CHECK(*message == toHost.at(atHost++));
  }
  CHECK(atGuest == toGuest.size());
  CHECK(atHost == toHost.size());
}
