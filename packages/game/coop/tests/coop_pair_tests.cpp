#include <doctest/doctest.h>

#include "support/coop_pair.hpp"

using namespace dwe::game::coop;
using dwe::game::coop::test::CoopPair;
using dwe::game::coop::test::CoopPairDesc;
using dwe::game::coop::test::pairIdentity;

TEST_CASE("the test pair connects a host and a guest, carries messages and can be cut") {
  CoopPair pair{{.hostName = "Mika", .guestName = "Ana"}};
  REQUIRE(pair.connect());
  CHECK(pair.host().remoteName() == "Ana");
  CHECK(pair.guest().remoteName() == "Mika");
  pair.deliver(pair.host(), Message{SyncWatch{.on = true}});
  const auto heard = CoopPair::drain(pair.guest());
  REQUIRE(heard.size() == 1);
  CHECK(std::holds_alternative<SyncWatch>(heard.front()));

  pair.cut();
  pair.pump(100, dwe::net::Millis{100});
  CHECK(pair.guest().phase() == LinkPhase::Failed);
  CHECK(pair.guest().failure() == LinkFailure::Silence);
}

TEST_CASE("a peer of the protocol before is refused, whichever side is behind") {
  Identity before = pairIdentity();
  before.protocol = ProtocolVersion - 1;
  for (const CoopPairDesc& desc :
       {CoopPairDesc{.hostIdentity = before}, CoopPairDesc{.guestIdentity = before}}) {
    CoopPair pair{desc};
    CHECK_FALSE(pair.connect());
    CHECK(pair.host().failure() == LinkFailure::ProtocolMismatch);
    CHECK(pair.guest().failure() == LinkFailure::ProtocolMismatch);
  }
}
