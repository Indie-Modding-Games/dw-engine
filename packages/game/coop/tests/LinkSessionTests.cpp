#include <CoopLink.hpp>
#include <CoopProtocol.hpp>
#include <PeerLink.hpp>

#include <doctest/doctest.h>

#include "support/coop_pair.hpp"

using namespace dwe::game::coop;
using dwe::game::coop::test::CoopPair;
using dwe::game::coop::test::pairIdentity;
namespace net = dwe::net;

namespace {

Message staleHello() {
  return Hello{
      .identity = pairIdentity(), .playerName = "Guest", .rejoinKey = 0, .catalogHash = {}};
}

Message staleWelcome() {
  return Welcome{.identity = pairIdentity(),
                 .accepted = true,
                 .assignedPlayer = GuestPlayerId,
                 .reason = RejectReason::None,
                 .sessionId = 1,
                 .hostName = "Host",
                 .seatKey = 0};
}

void replay(net::PeerLink& from, const Message& message) {
  from.send(net::Lane::Reliable, encode(message));
}

} // namespace

TEST_CASE("a handshake replayed on a session that already started ends that session") {
  SUBCASE("the host takes one hello per link") {
    CoopPair pair;
    REQUIRE(pair.connect());
    replay(pair.network().link(1), staleHello());
    pair.pump();
    CHECK(pair.host().phase() == LinkPhase::Failed);
    CHECK(pair.host().failure() == LinkFailure::Damaged);
  }
  SUBCASE("the guest takes one welcome per link") {
    CoopPair pair;
    REQUIRE(pair.connect());
    replay(pair.network().link(0), staleWelcome());
    pair.pump();
    CHECK(pair.guest().phase() == LinkPhase::Failed);
    CHECK(pair.guest().failure() == LinkFailure::Damaged);
  }
}

TEST_CASE("a new session on a new transport greets again and sees nothing of the previous one") {
  CoopPair previous;
  REQUIRE(previous.connect());
  previous.guest().leave();
  CoopPair next;
  REQUIRE(next.connect());
  CHECK(CoopPair::drain(next.host()).empty());
  CHECK(CoopPair::drain(next.guest()).empty());
}
