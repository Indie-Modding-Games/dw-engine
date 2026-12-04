// The shared world in free roam (#450): map changes, leads, NPCs and «Go to».

#include <doctest/doctest.h>

#include "CoopWorldSupport.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_world;

TEST_CASE(
    "in free roam the host's map change takes nobody, and a guest's own map is taken (#450)") {
  HostSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 550, 0), Millis{50});
  CHECK(session.host.bodyWanted(coop::GuestPlayerId, "room"));
  session.field.enterMapAt(roomMap("next"), at(-300.0F, 0.0F));
  const auto out = session.host.tick(session.field, session.serial + 1, 2, Millis{100});
  CHECK(messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId).empty());
  CHECK_FALSE(session.host.bodyWanted(coop::GuestPlayerId, "next"));
  // The guest walks on where it was, then through an exit of its own.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 6, 1, 600, 0),
                       Millis{150});
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 9, 1, 0, 0, "cave"),
                       Millis{200});
  CHECK(session.host.authority().find(coop::GuestPlayerId)->pose->mapId == "cave");
  CHECK(session.host.playersOn("cave") == std::vector<coop::PlayerId>{coop::GuestPlayerId});
  CHECK(session.host.away("next") == std::vector<coop::PlayerId>{coop::GuestPlayerId});
  // Coming to the host's map, it has a body there again, and is driven, not put back.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 12, 1, -200, 0, "next"),
                       Millis{250});
  CHECK(session.host.bodyWanted(coop::GuestPlayerId, "next"));
  const auto back = session.host.tick(session.field, session.serial + 1, 2, Millis{400});
  CHECK(messagesOf<coop::PlayerCorrection>(back, coop::GuestPlayerId).empty());
  const auto roster = messagesOf<coop::Roster>(back, coop::GuestPlayerId);
  REQUIRE_FALSE(roster.empty());
  CHECK(roster.back().players.back().mapId == "next");
}

TEST_CASE("in free roam a room reset still puts the guests on that map back at the host (#450)") {
  HostSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 550, 0), Millis{50});
  session.field.enterMapAt(roomMap("room"), at(-300.0F, 0.0F));
  const auto reset = session.host.tick(session.field, session.serial + 1, 2, Millis{100});
  const auto corrections = messagesOf<coop::PlayerCorrection>(reset, coop::GuestPlayerId);
  REQUIRE(corrections.size() == 1);
  CHECK(corrections.front().mapId == "room");
  CHECK(corrections.front().exit == 2);

  HostSession elsewhere;
  elsewhere.host.setRoam(coop::CoopRoam::Free);
  elsewhere.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 3, 1, 0, 0, "cave"),
                         Millis{50});
  elsewhere.field.enterMapAt(roomMap("room"), at(-300.0F, 0.0F));
  const auto out = elsewhere.host.tick(elsewhere.field, elsewhere.serial + 1, 2, Millis{100});
  CHECK(messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId).empty());
}

TEST_CASE("in free roam two guests on a map the host is not on are told of each other (#450)") {
  HostSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  constexpr coop::PlayerId Second = 2;
  REQUIRE(session.host.join("Other", "patamon", Millis{0}) == Second);
  REQUIRE(session.field.addPlayer(Second, at(-500.0F, 0.0F)));
  const auto placed = session.host.tick(session.field, session.serial, std::nullopt, Millis{10});
  const auto second = messagesOf<coop::PlayerCorrection>(placed, Second);
  REQUIRE(second.size() == 1);
  const std::uint16_t secondEpoch = second.front().epoch;
  CHECK(session.host.mapPlayers(Millis{20}).empty());

  auto firstState = stateOf(coop::GuestPlayerId, 3, 1, 100, 0, "cave");
  session.host.receive(coop::GuestPlayerId, firstState, Millis{50});
  auto secondState = stateOf(Second, 3, secondEpoch, -100, 40, "cave");
  secondState.fighting = true;
  session.host.receive(Second, secondState, Millis{50});
  const auto relay = session.host.mapPlayers(Millis{60});
  const auto toFirst = messagesOf<coop::MapPlayers>(relay, coop::GuestPlayerId);
  REQUIRE(toFirst.size() == 1);
  CHECK(toFirst.front().mapId == "cave");
  REQUIRE(toFirst.front().players.size() == 1);
  CHECK(toFirst.front().players.front().player == Second);
  CHECK(toFirst.front().players.front().z == 40);
  const auto toSecond = messagesOf<coop::MapPlayers>(relay, Second);
  REQUIRE(toSecond.size() == 1);
  REQUIRE(toSecond.front().players.size() == 1);
  CHECK(toSecond.front().players.front().player == coop::GuestPlayerId);

  // The roster says who fights, for the island map's markers.
  const auto out = session.host.tick(session.field, session.serial, std::nullopt, Millis{100});
  const auto roster = messagesOf<coop::Roster>(out, coop::GuestPlayerId);
  REQUIRE_FALSE(roster.empty());
  const auto fighter = std::ranges::find(roster.back().players, Second, &coop::RosterEntry::id);
  REQUIRE(fighter != roster.back().players.end());
  CHECK(fighter->fighting);

  // The first walks to the host's map: both are told once that nobody is with them any more.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 6, 1, 0, 0, "room"),
                       Millis{150});
  const auto apart = session.host.mapPlayers(Millis{160});
  REQUIRE(messagesOf<coop::MapPlayers>(apart, coop::GuestPlayerId).size() == 1);
  CHECK(messagesOf<coop::MapPlayers>(apart, coop::GuestPlayerId).front().players.empty());
  REQUIRE(messagesOf<coop::MapPlayers>(apart, Second).size() == 1);
  CHECK(messagesOf<coop::MapPlayers>(apart, Second).front().players.empty());
  CHECK(session.host.mapPlayers(Millis{170}).empty());

  // Back together on the cave, then the second leaves the session: the first is alone again.
  session.host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 9, 1, 100, 0, "cave"),
                       Millis{200});
  session.host.receive(Second, stateOf(Second, 6, secondEpoch, -100, 60, "cave"), Millis{200});
  CHECK(messagesOf<coop::MapPlayers>(session.host.mapPlayers(Millis{210}), coop::GuestPlayerId)
            .front()
            .players.size() == 1);
  // A player whose link went quiet (its seat waits for it) is not shown frozen.
  const auto quiet = messagesOf<coop::MapPlayers>(session.host.mapPlayers(Millis{1500}), Second);
  REQUIRE(quiet.size() == 1);
  CHECK(quiet.front().players.empty());
  session.host.receive(Second, stateOf(Second, 9, secondEpoch, -100, 80, "cave"), Millis{1600});
  CHECK(messagesOf<coop::MapPlayers>(session.host.mapPlayers(Millis{1610}), coop::GuestPlayerId)
            .front()
            .players.size() == 1);
  session.host.leave(Second);
  const auto alone =
      messagesOf<coop::MapPlayers>(session.host.mapPlayers(Millis{1620}), coop::GuestPlayerId);
  REQUIRE(alone.size() == 1);
  CHECK(alone.front().players.empty());

  // Together nothing is relayed.
  session.host.setRoam(coop::CoopRoam::Together);
  CHECK(session.host.mapPlayers(Millis{1630}).empty());
}

TEST_CASE("a guest that leads its map sends its NPCs while another player stands there (#450)") {
  dwe::scene::World world;
  Field field{world, originalRules()};
  field.enterMapAt(roomMap("cave"), at(0.0F, 0.0F));
  CoopGuestWorld guest{coop::GuestPlayerId};
  CHECK_FALSE(guest.leadNpcs(field, 3));
  const auto rosterWith = [](bool lead, std::string otherMap) {
    return coop::Roster{
        .revision = lead ? 7U : 6U,
        .players = {{.id = 0, .name = "Host", .partnerSpecies = {}, .mapId = "room"},
                    {.id = 1,
                     .name = "One",
                     .partnerSpecies = {},
                     .mapId = "cave",
                     .fighting = false,
                     .lead = lead},
                    {.id = 2, .name = "Two", .partnerSpecies = {}, .mapId = std::move(otherMap)}}};
  };
  guest.receive(rosterWith(false, "cave"));
  CHECK_FALSE(guest.session().leads("cave"));
  CHECK_FALSE(guest.leadNpcs(field, 3));
  guest.receive(rosterWith(true, "cave"));
  REQUIRE(guest.session().leads("cave"));
  const auto npcs = guest.leadNpcs(field, 3);
  REQUIRE(npcs);
  CHECK(npcs->mapId == "cave");
  CHECK(npcs->lead == coop::GuestPlayerId);
  CHECK(npcs->npcsWhole);
  CHECK_FALSE(guest.leadNpcs(field, 4));
  CHECK(guest.leadNpcs(field, 6)->tick == npcs->tick + 1);
  // Alone there: only now and then, for the host if it comes.
  guest.receive(coop::Roster{.revision = 8, .players = rosterWith(true, "plains").players});
  CHECK_FALSE(guest.leadNpcs(field, 9));
  CHECK(guest.leadNpcs(field, 30));
}

TEST_CASE("the host that comes to a map a guest led finds its NPCs where the lead's game had "
          "them, and the ones a battle took off stay off (#450)") {
  namespace field = dwe::game::field;
  HostSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  session.host.receive(coop::GuestPlayerId,
                       stateOf(coop::GuestPlayerId, 3, session.placed.epoch, 100, 0, "cave"),
                       Millis{50});
  static_cast<void>(session.host.mapPlayers(Millis{60}));
  REQUIRE(session.host.roamMaps().leadOf("cave") == coop::GuestPlayerId);
  const coop::EntityState moved{.networkId = coop::NpcNetworkBase + 1,
                                .owner = coop::HostPlayerId,
                                .role = coop::EntityRole::Npc,
                                .x = 1234,
                                .y = 0,
                                .z = -567,
                                .yaw = 16384,
                                .motion = coop::Motion::Walk};
  session.host.receive(coop::GuestPlayerId,
                       coop::LeadNpcs{.mapId = "cave",
                                      .lead = coop::GuestPlayerId,
                                      .tick = 1,
                                      .npcs = {moved},
                                      .npcsWhole = true},
                       Millis{70});
  session.host.receive(coop::GuestPlayerId, coop::NpcsGone{.mapId = "cave", .slots = {2}},
                       Millis{70});

  session.field.enterMapAt(roomMap("cave"), at(0.0F, 0.0F));
  std::vector<dwe::assets::MapNpc> records(3);
  for (std::size_t slot = 0; slot < records.size(); ++slot) {
    records[slot].typeId = 75;
    records[slot].scriptId = static_cast<std::int32_t>(slot) + 5;
    records[slot].position = {static_cast<std::int32_t>(slot) * 400, 0, 0};
  }
  field::FieldNpcs& npcs = session.field.npcs();
  npcs.enterMap(records);
  for (std::size_t slot = 0; slot < records.size(); ++slot) {
    REQUIRE(npcs.spawn(
        {.slot = slot, .species = 75, .autotalk = true, .model = "npc", .radius = 100.0F}));
  }
  static_cast<void>(session.host.tick(session.field, 2, std::nullopt, Millis{100}));
  const auto pose = [&npcs](std::size_t slot) -> std::optional<field::NpcPose> {
    const auto poses = npcs.poses();
    const auto found = std::ranges::find(poses, slot, &field::NpcPose::slot);
    return found != poses.end() ? std::optional{*found} : std::nullopt;
  };
  REQUIRE(pose(1));
  CHECK(pose(1)->position.x == doctest::Approx(1234.0F));
  CHECK(pose(1)->position.z == doctest::Approx(-567.0F));
  CHECK_FALSE(npcs.mirrored(1));
  REQUIRE(pose(0));
  CHECK(pose(0)->position.x == doctest::Approx(0.0F));
  CHECK_FALSE(pose(2));
}

TEST_CASE("in free roam a guest back in its seat is put back on its map, not a group map (#450)") {
  const auto rejoin = [](std::string_view leftOn, bool held, bool groupCave) {
    auto session = std::make_unique<HostSession>();
    session->host.setRoam(coop::CoopRoam::Free);
    if (groupCave) {
      session->host.freeRoam().setGroupMaps([](std::string_view map) { return map == "cave"; });
    }
    session->host.receive(
        coop::GuestPlayerId,
        stateOf(coop::GuestPlayerId, 3, session->placed.epoch, 120, 40, std::string{leftOn}),
        Millis{50});
    session->host.leave(coop::GuestPlayerId);
    const std::vector<coop::PlayerId> seats =
        held ? std::vector{coop::GuestPlayerId} : std::vector<coop::PlayerId>{};
    session->host.freeRoam().keepSeats(seats);
    REQUIRE(session->host.join("Guest", "gabumon", Millis{100}, coop::GuestPlayerId) ==
            coop::GuestPlayerId);
    const auto out = session->host.tick(session->field, session->serial, std::nullopt, Millis{120});
    const auto corrections = messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId);
    REQUIRE(corrections.size() == 1);
    return std::pair{std::move(session), corrections.front()};
  };

  auto [session, back] = rejoin("cave", true, false);
  CHECK(back.mapId == "cave");
  CHECK(back.x == 120);
  CHECK(back.z == 40);
  CHECK_FALSE(back.exit);
  CHECK_FALSE(session->host.bodyWanted(coop::GuestPlayerId, "room"));
  // What it reports from the host's map before it gets there says nothing of where it is.
  session->host.receive(coop::GuestPlayerId, stateOf(coop::GuestPlayerId, 1, 0, 500, 0, "room"),
                        Millis{140});
  CHECK_FALSE(session->host.bodyWanted(coop::GuestPlayerId, "room"));
  session->host.receive(coop::GuestPlayerId,
                        stateOf(coop::GuestPlayerId, 4, back.epoch, 130, 40, "cave"), Millis{200});
  CHECK(session->host.playersOn("cave") == std::vector<coop::PlayerId>{coop::GuestPlayerId});
  session->host.receive(coop::GuestPlayerId,
                        stateOf(coop::GuestPlayerId, 7, back.epoch, 0, 0, "room"), Millis{250});
  CHECK(session->host.bodyWanted(coop::GuestPlayerId, "room"));

  CHECK(rejoin("room", true, false).second.mapId == "room");
  CHECK(rejoin("cave", false, false).second.mapId == "room");
  CHECK(rejoin("cave", true, true).second.mapId == "room");
}

TEST_CASE("in free roam «Go to» puts a guest where the other player stands, by the rules (#450)") {
  HostSession session;
  session.host.setRoam(coop::CoopRoam::Free);
  constexpr coop::PlayerId Second = 2;
  REQUIRE(session.host.join("Other", "patamon", Millis{0}) == Second);
  REQUIRE(session.field.addPlayer(Second, at(-500.0F, 0.0F)));
  const auto placed = session.host.tick(session.field, session.serial, std::nullopt, Millis{10});
  const std::uint16_t secondEpoch =
      messagesOf<coop::PlayerCorrection>(placed, Second).front().epoch;
  session.host.receive(coop::GuestPlayerId,
                       stateOf(coop::GuestPlayerId, 3, session.placed.epoch, 100, 0, "cave"),
                       Millis{50});
  session.host.receive(Second, stateOf(Second, 3, secondEpoch, -100, 40, "lake"), Millis{50});
  const auto ask = [&](coop::PlayerId from, coop::PlayerId to, Millis now) {
    session.host.receive(from, coop::TravelAsk{.to = to}, now);
    return messagesOf<coop::PlayerCorrection>(
        session.host.tick(session.field, session.serial, std::nullopt, now), from);
  };

  // Not to itself, nor to the map it is on, nor in a group map without the host.
  CHECK(ask(coop::GuestPlayerId, coop::GuestPlayerId, Millis{60}).empty());
  session.host.freeRoam().setGroupMaps([](std::string_view map) { return map == "lake"; });
  CHECK(ask(coop::GuestPlayerId, Second, Millis{70}).empty());
  session.host.freeRoam().setGroupMaps({});
  // Nor while it fights.
  auto fighting = stateOf(coop::GuestPlayerId, 4, session.placed.epoch, 100, 0, "cave");
  fighting.fighting = true;
  session.host.receive(coop::GuestPlayerId, fighting, Millis{80});
  CHECK(ask(coop::GuestPlayerId, Second, Millis{90}).empty());
  session.host.receive(coop::GuestPlayerId,
                       stateOf(coop::GuestPlayerId, 5, session.placed.epoch, 100, 0, "cave"),
                       Millis{100});

  const auto there = ask(coop::GuestPlayerId, Second, Millis{110});
  REQUIRE(there.size() == 1);
  CHECK(there.front().mapId == "lake");
  CHECK(there.front().x == -100);
  CHECK(there.front().z == 40);
  CHECK(session.host.away("room") == std::vector<coop::PlayerId>{coop::GuestPlayerId, Second});
  // One move at a time: until it reports from there, another ask waits for nothing.
  CHECK(ask(coop::GuestPlayerId, coop::HostPlayerId, Millis{120}).empty());
  session.host.receive(coop::GuestPlayerId,
                       stateOf(coop::GuestPlayerId, 8, there.front().epoch, -100, 40, "lake"),
                       Millis{150});
  CHECK(session.host.playersOn("lake") == std::vector<coop::PlayerId>{coop::GuestPlayerId, Second});

  // To the host: at the host's place, with a body in its field again.
  const auto home = ask(coop::GuestPlayerId, coop::HostPlayerId, Millis{200});
  REQUIRE(home.size() == 1);
  CHECK(home.front().mapId == "room");
  CHECK(home.front().x == 0);
  CHECK(session.host.bodyWanted(coop::GuestPlayerId, "room"));

  // Together nobody travels.
  session.host.setRoam(coop::CoopRoam::Together);
  CHECK(ask(Second, coop::HostPlayerId, Millis{300}).empty());
}
