// The shared world's claims: a chest or an item on the ground goes to one player, once.

#include <doctest/doctest.h>

#include "CoopWorldStateSupport.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_world_state;

TEST_CASE("a chest taken by two players within one round trip gives its item to one of them") {
  using State = FieldItemClaim::State;
  SUBCASE("the host and a guest: the host's take is at once, the guest's claim comes too late") {
    Session session;
    REQUIRE(session.hostGame.takeChest());
    session.firstGame.claimTake(true, 0);
    session.exchange();
    CHECK(session.firstGame.claimed() == State::Sent);
    const auto claims = sent<coop::ItemClaim>(session.lastFirst.out, coop::HostPlayerId);
    REQUIRE(claims.size() == 1);
    CHECK(claims.front().kind == coop::ClaimKind::Chest);
    CHECK(claims.front().key == ChestTrigger);
    const CoopWorldShare answered = session.exchange();
    const auto answers = sent<coop::ClaimAnswer>(answered.out, 1);
    REQUIRE(answers.size() == 1);
    CHECK_FALSE(answers.front().granted);
    CHECK(session.firstGame.claimed() == State::Refused);
    CHECK(session.firstGame.items.chests()[0]->taken);
  }
  SUBCASE("two guests: the first claim the host reads gets it, the other is refused") {
    Session session;
    session.firstGame.claimTake(true, 0);
    session.secondGame.claimTake(true, 0);
    session.exchange();
    session.exchange();
    CHECK(session.firstGame.claimed() == State::Granted);
    CHECK(session.secondGame.claimed() == State::Refused);
    // Every game shows it taken by the host's word; the host's own player finds it so.
    CHECK(session.hostGame.trigger(ChestTrigger));
    CHECK(session.firstGame.trigger(ChestTrigger));
    CHECK(session.secondGame.items.chests()[0]->taken);
    CHECK_FALSE(session.hostGame.takeChest());
    // A claim sent again is answered once.
    auto hostView = session.hostGame.view();
    session.host.receive(1,
                         coop::ItemClaim{.claim = 1,
                                         .kind = coop::ClaimKind::Chest,
                                         .key = ChestTrigger,
                                         .id = 0,
                                         .mapId = "room"},
                         Millis{0});
    CHECK(sent<coop::ClaimAnswer>(session.host.share(hostView).out, 1).empty());
  }
}

TEST_CASE("an item on the ground goes to the one player who picks it up, once") {
  using State = FieldItemClaim::State;
  Session session;
  REQUIRE(session.hostGame.items.spawn(itemTable().handleOf(itemTable().entries().front()),
                                       {.column = 4, .row = 5}, 0.0F));
  REQUIRE(session.hostGame.items.spawn(itemTable().handleOf(itemTable().entries().back()),
                                       {.column = 6, .row = 5}, 0.0F));
  session.exchange();
  REQUIRE(session.firstGame.lying(0));
  REQUIRE(session.secondGame.lying(1));
  CHECK(session.firstGame.items.ground()[0]->item ==
        itemTable().handleOf(itemTable().entries().front()));

  // The host and a guest take the same item within one round trip: the host's pick-up is at once
  // and the guest's claim is refused; the item stays on the guest's ground until the host's list.
  session.hostGame.items.remove(0);
  session.firstGame.claimTake(false, 0);
  session.exchange();
  CHECK(session.firstGame.claimed() == State::Sent);
  session.exchange();
  CHECK(session.firstGame.claimed() == State::Refused);
  CHECK_FALSE(session.firstGame.lying(0));

  // Two guests take the other one: the first claim gets it and it leaves every ground.
  session.firstGame.claimTake(false, 1);
  session.secondGame.claimTake(false, 1);
  session.exchange();
  const CoopWorldShare after = session.exchange();
  CHECK(session.firstGame.claimed() == State::Granted);
  CHECK(session.secondGame.claimed() == State::Refused);
  CHECK_FALSE(session.hostGame.lying(1));
  const auto groundAfter = sent<coop::GroundItems>(after.out, 2);
  REQUIRE_FALSE(groundAfter.empty());
  CHECK(groundAfter.back().items.empty());
  session.exchange();
  CHECK_FALSE(session.firstGame.lying(1));
  CHECK_FALSE(session.secondGame.lying(1));

  // Off the host's map a guest's ground is its own: its take needs no claim.
  session.firstGame.mapId = "elsewhere";
  session.firstGame.serial = 5;
  session.firstGame.items.enterMap("elsewhere");
  REQUIRE(session.firstGame.items.spawn(itemTable().handleOf(itemTable().entries().back()),
                                        {.column = 1, .row = 1}, 0.0F));
  session.exchange();
  CHECK(session.firstGame.lying(0));
  session.firstGame.claimTake(false, 0);
  session.exchange();
  CHECK(session.firstGame.claimed() == State::Granted);
  CHECK(sent<coop::ItemClaim>(session.lastFirst.out, coop::HostPlayerId).empty());
}

TEST_CASE("a guest's granted pick-up of the last item on the ground leaves its slot readable") {
  using State = FieldItemClaim::State;
  Session session;
  REQUIRE(session.hostGame.items.spawn(itemTable().handleOf(itemTable().entries().front()),
                                       {.column = 4, .row = 5}, 0.0F));
  session.exchange();
  REQUIRE(session.firstGame.items.groundAt(0));
  session.firstGame.claimTake(false, 0);
  session.exchange();
  session.exchange();
  REQUIRE(session.firstGame.claimed() == State::Granted);
  CHECK_FALSE(session.hostGame.items.groundAt(0));
  // The item notice reads its slot again once the host's word is in (FieldItemsScreen).
  REQUIRE_FALSE(session.firstGame.items.ground().empty());
  CHECK_FALSE(session.firstGame.items.ground()[0]);
  CHECK_FALSE(session.secondGame.items.ground()[0]);
}

TEST_CASE("a guest's step from before the host reset the room does not outlive the reset") {
  constexpr std::int32_t Path = 161;
  constexpr std::int32_t NextPath = 162;
  Session session;
  REQUIRE(session.firstGame.story.setTrigger(Path, true));
  session.exchange();
  session.exchange();
  REQUIRE(session.hostGame.trigger(Path));
  // The host's script warps it back onto the room and clears the path while the guest's next
  // step is on its way.
  session.hostGame.serial = 2;
  REQUIRE(session.hostGame.story.setTrigger(Path, false));
  REQUIRE(session.firstGame.story.setTrigger(NextPath, true));
  session.exchange();
  session.exchange();
  session.exchange();
  CHECK_FALSE(session.hostGame.trigger(Path));
  CHECK_FALSE(session.hostGame.trigger(NextPath));
  CHECK_FALSE(session.firstGame.trigger(Path));
  CHECK_FALSE(session.firstGame.trigger(NextPath));
  CHECK_FALSE(session.secondGame.trigger(NextPath));
  REQUIRE(session.firstGame.story.setTrigger(NextPath, true));
  session.exchange();
  session.exchange();
  CHECK(session.hostGame.trigger(NextPath));
  CHECK(session.secondGame.trigger(NextPath));
}
