// The shared world in free roam (#450): the maps the host is not on, their leads and their enemies.

#include <doctest/doctest.h>

#include "CoopWorldStateSupport.hpp"
#include "NpcRowSupport.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_world_state;

TEST_CASE("in free roam a door moved where the host is not reaches the players there, and those "
          "who come later, until nobody stands there (#450)") {
  WorldSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  std::uint32_t sequence = 10;
  const auto standOn = [&](coop::PlayerId id, WorldGame& game, const std::string& map) {
    hearStanding(session.host, id, sequence += 3, map);
    game.mapId = map;
    ++game.serial;
  };
  standOn(1, session.firstGame, "cave");
  standOn(2, session.secondGame, "cave");
  session.exchange();
  session.exchange();

  const coop::WorldEdit door = doorEdit();
  session.firstGame.mapEdits = {door};
  session.exchange();
  // The host stands elsewhere: its field keeps its own map; the other guest there moves it.
  CHECK(session.exchange().mapEdits.empty());
  CHECK(session.lastSecond.mapEdits == std::vector{door});

  // The second guest goes and comes back: its new load gets the door as it is now.
  standOn(2, session.secondGame, "plains");
  session.exchange();
  standOn(2, session.secondGame, "cave");
  const CoopWorldShare back = session.exchange();
  const auto edits = messagesOf<coop::MapEdits>(back.out, 2);
  REQUIRE(edits.size() == 1);
  CHECK(edits.front().mapId == "cave");
  CHECK(edits.front().edits == std::vector{door});
  CHECK(session.lastSecond.mapEdits == std::vector{door});
  CHECK(messagesOf<coop::MapEdits>(session.exchange().out, 2).empty());

  // The host comes to the guests' map: its field takes the door too.
  session.hostGame.mapId = "cave";
  ++session.hostGame.serial;
  CHECK(session.exchange().mapEdits == std::vector{door});

  // Once nobody stands on it, the map is loaded fresh again.
  session.hostGame.mapId = "room";
  ++session.hostGame.serial;
  standOn(1, session.firstGame, "plains");
  standOn(2, session.secondGame, "plains");
  session.exchange();
  standOn(1, session.firstGame, "cave");
  CHECK(messagesOf<coop::MapEdits>(session.exchange().out, 1).empty());
}

namespace {

using State = FieldItemClaim::State;

// Two guests on "cave" in free roam while the host stays on "room": the first one there leads it.
struct CaveLead {
  WorldSession session;
  std::uint32_t sequence = 10;

  CaveLead() { session.host.setRoam(coop::CoopRoam::Free); }

  void standOn(coop::PlayerId id, WorldGame& game, const std::string& map, Millis at = Millis{0}) {
    hearStanding(session.host, id, sequence += 3, map, at);
    if (game.mapId != map) {
      game.mapId = map;
      ++game.serial;
      game.items.enterMap(map);
    }
  }

  void bothStandOn(const std::string& first, const std::string& second, Millis at) {
    standOn(1, session.firstGame, first, at);
    standOn(2, session.secondGame, second, at);
  }

  void firstLeads() {
    bothStandOn("cave", "cave", Millis{0});
    static_cast<void>(session.host.mapPlayers(Millis{50}));
    CHECK(session.host.roamMaps().leadOf("cave") == coop::PlayerId{1});
    REQUIRE(session.host.authority().find(1) != nullptr);
    CHECK(session.host.authority().find(1)->lead);
    CHECK_FALSE(session.host.authority().find(2)->lead);
    CHECK_FALSE(session.host.roamMaps().leadOf("room"));
    const coop::Roster roster = dwe::app::test::rosterOfThree(100, "room", true, "cave");
    session.first.receive(wire(roster));
    session.second.receive(wire(roster));
    CHECK(session.first.session().leads("cave"));
    CHECK_FALSE(session.second.session().leads("cave"));
    CHECK(session.second.session().sharesMap("cave"));
    session.exchange();
  }

  // The lead's NPCs go to the other guest there; another guest's are not taken.
  void relaysLeadNpcs() {
    const coop::LeadNpcs npcs{.mapId = "cave", .lead = 1, .tick = 4, .npcs = {}, .npcsWhole = true};
    session.host.receive(1, wire(npcs), Millis{60});
    coop::LeadNpcs notLead = npcs;
    notLead.lead = 2;
    session.host.receive(2, wire(notLead), Millis{60});
    const auto relayed = session.host.mapPlayers(Millis{70});
    CHECK(messagesOf<coop::LeadNpcs>(relayed, 2) == std::vector{npcs});
    CHECK(messagesOf<coop::LeadNpcs>(relayed, 1).empty());
  }

  // An enemy a battle of the second guest's took off goes off the lead's map too (told as its
  // battle stage still hides the others), and is told to whoever comes there while someone stays.
  void relaysGoneEnemy() {
    session.host.receive(2,
                         coop::PlayerState{.player = 2,
                                           .sequence = sequence += 3,
                                           .epoch = 1,
                                           .mapId = "cave",
                                           .motion = coop::Motion::Idle,
                                           .away = true,
                                           .fighting = true},
                         Millis{75});
    session.host.receive(2, wire(coop::NpcsGone{.mapId = "cave", .slots = {3}}), Millis{80});
    const CoopWorldShare gone = session.exchange();
    CHECK(messagesOf<coop::NpcsGone>(gone.out, 1) ==
          std::vector{coop::NpcsGone{.mapId = "cave", .slots = {3}}});
    CHECK(messagesOf<coop::NpcsGone>(gone.out, 2).empty());
  }

  // The lead's ground is the other guest's too; a pick-up there is claimed through the host.
  void sharesGround() {
    REQUIRE(session.firstGame.items.ground().spawn(meatItem(), {.column = 4, .row = 5}, 0.0F));
    session.exchange();
    session.exchange();
    CHECK(session.secondGame.lying(0));
    session.secondGame.claimTake(false, 0);
    session.exchange();
    CHECK(session.secondGame.claimed() == State::Sent);
    const CoopWorldShare taken = session.exchange();
    REQUIRE(messagesOf<coop::GroundTaken>(taken.out, 1).size() == 1);
    CHECK(messagesOf<coop::GroundTaken>(taken.out, 1).front().slot == 0);
    CHECK(session.secondGame.claimed() == State::Granted);
    CHECK_FALSE(session.firstGame.lying(0));
    session.exchange();
    CHECK_FALSE(session.secondGame.lying(0));
  }

  // Both reach for the same item: the first claim the host takes gets it, the lead's included.
  void racesForAnItem() {
    REQUIRE(session.firstGame.items.ground().spawn(medicineItem(), {.column = 6, .row = 5}, 0.0F));
    session.exchange();
    session.exchange();
    REQUIRE(session.secondGame.lying(0));
    session.firstGame.claimTake(false, 0);
    session.secondGame.claimTake(false, 0);
    session.exchange();
    session.exchange();
    CHECK(session.firstGame.claimed() == State::Granted);
    CHECK(session.secondGame.claimed() == State::Refused);
  }

  // A hitch of the lead's game keeps its map; quiet for CoopLeadQuiet and CoopLeadQuietPaces it is
  // not the lead any more: the other guest leads, and the old lead's ground is no longer claimed.
  void handsTheLeadOver() {
    standOn(2, session.secondGame, "cave", Millis{2600});
    static_cast<void>(session.host.mapPlayers(Millis{2600}));
    CHECK(session.host.roamMaps().leadOf("cave") == coop::PlayerId{1});
    // A hitch of the host's own game: long on the clock, but it missed few of the lead's updates.
    standOn(2, session.secondGame, "cave", Millis{4500});
    static_cast<void>(session.host.mapPlayers(Millis{4500}));
    CHECK(session.host.roamMaps().leadOf("cave") == coop::PlayerId{1});
    for (std::int64_t at = 4600; at < 4600 + CoopLeadQuietPaces; ++at) {
      standOn(2, session.secondGame, "cave", Millis{at});
      static_cast<void>(session.host.mapPlayers(Millis{at}));
    }
    CHECK(session.host.roamMaps().leadOf("cave") == coop::PlayerId{2});
    CHECK(session.host.authority().find(2)->lead);
    CHECK_FALSE(session.host.authority().find(1)->lead);
    CHECK(session.host.roamMaps().groundOf("cave") == nullptr);
  }

  // The second guest goes and comes back: the NPCs gone there are told again.
  void tellsGoneEnemiesAgain() {
    bothStandOn("cave", "plains", Millis{5000});
    static_cast<void>(session.host.mapPlayers(Millis{5010}));
    session.exchange();
    standOn(2, session.secondGame, "cave", Millis{5020});
    static_cast<void>(session.host.mapPlayers(Millis{5030}));
    CHECK(messagesOf<coop::NpcsGone>(session.exchange().out, 2) ==
          std::vector{coop::NpcsGone{.mapId = "cave", .slots = {3}}});
    CHECK(session.host.roamMaps().leadOf("cave") == coop::PlayerId{1});
  }

  // Once nobody stands there, the map starts fresh.
  void startsFresh() {
    bothStandOn("plains", "plains", Millis{5040});
    static_cast<void>(session.host.mapPlayers(Millis{5050}));
    session.exchange();
    standOn(2, session.secondGame, "cave", Millis{5060});
    static_cast<void>(session.host.mapPlayers(Millis{5070}));
    CHECK(messagesOf<coop::NpcsGone>(session.exchange().out, 2).empty());
  }
};

} // namespace

TEST_CASE("in free roam the first guest on a map the host is not on leads it: its NPCs, the NPCs a "
          "battle there took off and its ground reach the other guest there (#450)") {
  CaveLead cave;
  cave.firstLeads();
  cave.relaysLeadNpcs();
  cave.relaysGoneEnemy();
  cave.sharesGround();
  cave.racesForAnItem();
  cave.handsTheLeadOver();
  cave.tellsGoneEnemiesAgain();
  cave.startsFresh();
}

TEST_CASE("a guest away from the host tells only the enemies its battle took off, and takes off "
          "the ones the host tells (#450)") {
  namespace field = dwe::game::field;
  WorldGame game;
  game.mapId = "cave";
  ++game.serial;
  game.items.enterMap("cave");
  dwe::scene::World world;
  field::FieldNpcs npcs{world, field::testing::originalRules().npc, 1.0F / 30.0F};
  dwe::app::test::spawnRow(npcs, dwe::app::test::npcRow(4, 75, 5), 75);
  const auto standing = [&npcs](std::size_t slot) {
    return std::ranges::contains(npcs.mirrors().poses(), slot, &field::NpcPose::slot);
  };
  const auto rosterWithHostOn = [](std::string hostMap, std::uint32_t revision) {
    return dwe::app::test::rosterOfThree(revision, std::move(hostMap), true, "cave");
  };
  CoopGuestWorld guest{2};
  guest.receive(wire(rosterWithHostOn("room", 5)));
  const auto share = [&] {
    auto view = game.view();
    view.npcs = &npcs;
    return guest.share(view);
  };
  static_cast<void>(share());

  // The battle took its enemy and the NPCs off the screen; only the enemy is news.
  guest.noteFought(std::vector<std::int16_t>{2});
  for (const std::size_t slot : {1U, 2U}) {
    REQUIRE(npcs.absences().takeOffUntilReload(slot));
  }
  CHECK(messagesOf<coop::NpcsGone>(share().out, coop::HostPlayerId) ==
        std::vector{coop::NpcsGone{.mapId = "cave", .slots = {2}}});
  CHECK(messagesOf<coop::NpcsGone>(share().out, coop::HostPlayerId).empty());

  // Another guest's battle there: its enemy goes off this map too, and is not told back.
  guest.receive(wire(coop::NpcsGone{.mapId = "cave", .slots = {0}}));
  guest.receive(wire(coop::NpcsGone{.mapId = "plains", .slots = {3}}));
  CHECK(messagesOf<coop::NpcsGone>(share().out, coop::HostPlayerId).empty());
  CHECK_FALSE(standing(0));
  CHECK(standing(3));

  // With the host on the map too: a partner that fights apart fights there in its own game.
  guest.receive(wire(rosterWithHostOn("cave", 6)));
  guest.noteFought(std::vector<std::int16_t>{3});
  REQUIRE(npcs.absences().takeOffUntilReload(3));
  CHECK(messagesOf<coop::NpcsGone>(share().out, coop::HostPlayerId) ==
        std::vector{coop::NpcsGone{.mapId = "cave", .slots = {3}}});
}

TEST_CASE("the enemy that a guest beat in its own game goes off the host's map in both roams") {
  namespace field = dwe::game::field;
  for (const coop::CoopRoam roam : {coop::CoopRoam::Together, coop::CoopRoam::Free}) {
    CAPTURE(static_cast<int>(roam));
    WorldSession session;
    session.host.setRoam(roam);
    const std::string map = session.hostGame.mapId;
    dwe::scene::World hostScene;
    field::Field hostField{hostScene, field::testing::originalRules()};
    hostField.enterMapAt(field::testing::roomMap(map), {.position = {}, .yaw = 0.0F});
    static_cast<void>(session.host.tick(hostField, 1, std::nullopt, Millis{0}));
    dwe::scene::World world;
    field::FieldNpcs npcs{world, field::testing::originalRules().npc, 1.0F / 30.0F};
    dwe::app::test::spawnRow(npcs, dwe::app::test::npcRow(4, 75, 5), 75);
    const auto standing = [&npcs](std::size_t slot) {
      return std::ranges::contains(npcs.mirrors().poses(), slot, &field::NpcPose::slot);
    };
    session.host.receive(1, wire(coop::NpcsGone{.mapId = map, .slots = {2}}), Millis{10});
    auto view = session.hostGame.view();
    view.npcs = &npcs;
    static_cast<void>(session.host.share(view));
    CHECK_FALSE(standing(2));
    CHECK(standing(3));
    static_cast<void>(session.host.share(view));
    CHECK(standing(3));
  }
}
