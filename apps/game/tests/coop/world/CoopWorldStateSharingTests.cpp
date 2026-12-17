// The shared world's facts: triggers and doors one game sets reach the others, late joiners
// included.

#include <doctest/doctest.h>

#include "CoopWorldStateSupport.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_world_state;

TEST_CASE("a chest trigger a guest's game sets is taken in the host's world and every guest's") {
  WorldSession session;
  REQUIRE(session.firstGame.takeChest());
  // The guest's game asks; the host takes it, applies it and tells every guest.
  auto firstView = session.firstGame.view();
  const CoopWorldShare asked = session.first.share(firstView);
  const auto asks = messagesOf<coop::WorldAsk>(asked.out, coop::HostPlayerId);
  REQUIRE(asks.size() == 1);
  CHECK(asks.front().edits ==
        std::vector<coop::WorldEdit>{
            {.kind = coop::WorldEditKind::Trigger, .key = ChestTrigger, .value = 1}});
  deliver(asked.out, 1, session.host);
  // A resend of the same ask is not applied again.
  deliver(asked.out, 1, session.host);
  auto hostView = session.hostGame.view();
  const CoopWorldShare change = session.host.share(hostView);
  CHECK(session.hostGame.trigger(ChestTrigger));
  // The host's chest shows taken at once, drawer out.
  CHECK(session.hostGame.items.chests().slots()[0]->taken);
  CHECK(session.hostGame.items.chests().slots()[0]->tray == ChestTrayOut);
  const auto toSecond = messagesOf<coop::WorldChange>(change.out, 2);
  REQUIRE(toSecond.size() == 1);
  CHECK(toSecond.front().origin == 1);
  CHECK(messagesOf<coop::WorldChange>(change.out, 1).size() == 1);
  const std::uint32_t revision = session.host.ledger().revision();

  deliver(change.out, 2, session.second);
  deliver(change.out, 2, session.second);
  auto secondView = session.secondGame.view();
  const CoopWorldShare taken = session.second.share(secondView);
  CHECK(session.secondGame.trigger(ChestTrigger));
  CHECK(session.secondGame.items.chests().slots()[0]->taken);
  CHECK(session.second.worldRevision() == revision);
  // What came from the host is never sent back as the guest's own news.
  CHECK(messagesOf<coop::WorldAsk>(taken.out, coop::HostPlayerId).empty());
  // Nothing more on the next ticks: the world agrees.
  const CoopWorldShare quiet = session.exchange();
  CHECK(messagesOf<coop::WorldChange>(quiet.out, 1).empty());
  CHECK(messagesOf<coop::WorldAsk>(session.lastFirst.out, coop::HostPlayerId).empty());
  CHECK(session.host.ledger().revision() == revision);
}

TEST_CASE("the host's own interactions reach every guest; a player's own facts stay home") {
  WorldSession session;
  REQUIRE(session.hostGame.story.setTrigger(120, true));
  REQUIRE(session.hostGame.story.setVariable(7, 42));
  REQUIRE(session.hostGame.story.setTrigger(MedalTrigger, true));
  REQUIRE(session.hostGame.story.setVariable(FrozenVariable, 3));
  REQUIRE(session.firstGame.story.setTrigger(TalkFacingTrigger, true));
  const CoopWorldShare out = session.exchange();
  const auto changes = messagesOf<coop::WorldChange>(out.out, 1);
  REQUIRE(changes.size() == 1);
  CHECK(changes.front().edits.size() == 2);
  CHECK(session.firstGame.trigger(120));
  CHECK(session.secondGame.story.variable(7).value() == 42);
  // The host's medal and freeze stay in its game; the guest's talk facing stays in its own.
  CHECK_FALSE(session.firstGame.trigger(MedalTrigger));
  CHECK(session.firstGame.story.variable(FrozenVariable).value() == 0);
  CHECK(messagesOf<coop::WorldAsk>(session.lastFirst.out, coop::HostPlayerId).empty());
  CHECK_FALSE(session.hostGame.trigger(TalkFacingTrigger));
}

TEST_CASE("a guest that joins late or changes map gets the world as it is now") {
  WorldGame hostGame;
  CoopHostWorld host{"Host", "agumon"};
  REQUIRE(hostGame.story.setTrigger(300, true));
  REQUIRE(hostGame.story.setVariable(200, 9));
  REQUIRE(hostGame.story.setTrigger(MedalTrigger, true));
  REQUIRE(hostGame.takeChest());
  REQUIRE(hostGame.items.ground().spawn(medicineItem(), {.column = 10, .row = 12}, 0.0F));
  auto hostView = hostGame.view();
  (void)host.share(hostView);

  // A guest whose copy of the world is older (its game started from an earlier save).
  WorldGame late;
  REQUIRE(late.story.setTrigger(301, true));
  CoopGuestWorld guest{1};
  REQUIRE(host.join("Late", "gabumon", Millis{0}) == coop::PlayerId{1});
  hostView = hostGame.view();
  const CoopWorldShare joined = host.share(hostView);
  const auto parts = messagesOf<coop::WorldSync>(joined.out, 1);
  CHECK(parts.size() == 2);
  CHECK(messagesOf<coop::GroundItems>(joined.out, 1).size() == 1);
  deliver(joined.out, 1, guest);
  auto view = late.view();
  (void)guest.share(view);
  CHECK(late.trigger(300));
  CHECK_FALSE(late.trigger(301));
  CHECK(late.story.variable(200).value() == 9);
  CHECK(late.items.chests().slots()[0]->taken);
  CHECK_FALSE(late.trigger(MedalTrigger));
  // On the host's map its ground is the host's.
  REQUIRE(late.items.ground().slots().size() == 1);
  CHECK(late.items.ground().slots()[0]->cell ==
        dwe::assets::CollisionCell{.column = 10, .row = 12});

  // The host changes map: everyone gets the whole story again, and the new ground.
  hostGame.mapId = "next";
  hostGame.serial = 2;
  hostGame.items.enterMap("next");
  hostView = hostGame.view();
  const CoopWorldShare moved = host.share(hostView);
  CHECK(messagesOf<coop::WorldSync>(moved.out, 1).size() == 2);
  const auto ground = messagesOf<coop::GroundItems>(moved.out, 1);
  REQUIRE(ground.size() == 1);
  CHECK(ground.front().mapId == "next");
  CHECK(ground.front().items.empty());
}

TEST_CASE("a door a guest's script moves moves on the host's map and for the others there") {
  WorldSession session;
  const coop::WorldEdit door = doorEdit();
  const coop::WorldEdit gate{
      .kind = coop::WorldEditKind::MapBlock, .key = 20, .value = 21, .width = 2, .height = 1};
  session.firstGame.mapEdits = {door, gate};
  session.exchange();
  const CoopWorldShare host = session.exchange();
  CHECK(host.mapEdits == std::vector<coop::WorldEdit>{door, gate});
  // The second guest on the map moves it too; the first already did it itself.
  CHECK(session.lastSecond.mapEdits == std::vector<coop::WorldEdit>{door, gate});
  CHECK(session.lastFirst.mapEdits.empty());

  // A door of a map the host is not on is nobody's.
  session.firstGame.mapId = "elsewhere";
  session.firstGame.mapEdits = {door};
  session.exchange();
  CHECK(session.exchange().mapEdits.empty());
}

TEST_CASE("together a door only moves on the host's map, and no map's edits are kept (#450)") {
  WorldSession session;
  const coop::WorldEdit door = doorEdit();
  session.firstGame.mapEdits = {door};
  session.exchange();
  CHECK(session.exchange().mapEdits == std::vector{door});
  session.host.receive(
      2,
      coop::PlayerState{
          .player = 2, .sequence = 40, .epoch = 1, .mapId = "plains", .motion = coop::Motion::Idle},
      Millis{0});
  session.exchange();
  session.host.receive(
      2,
      coop::PlayerState{
          .player = 2, .sequence = 43, .epoch = 1, .mapId = "room", .motion = coop::Motion::Idle},
      Millis{0});
  CHECK(messagesOf<coop::MapEdits>(session.exchange().out, 2).empty());
}
