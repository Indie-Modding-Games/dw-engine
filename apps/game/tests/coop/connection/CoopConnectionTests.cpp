// The co-op connection: the room handshake, the code, the link handed to play and how a room ends.

#include <doctest/doctest.h>

#include "CoopConnectionSupport.hpp"

using namespace dwe::app;
using namespace dwe::app::test::coop_connection;

TEST_CASE("cooperative connection host and guest complete the room handshake") {
  dwe::net::LoopbackNetwork network{{}};
  CoopConnection host{roomDesc(
      [&](const std::optional<dwe::net::PublicHost>&) {
        return std::make_unique<BorrowedPeer>(network.link(0));
      },
      {})};
  CoopConnection guest{roomDesc({}, [&](std::string_view code) {
    CHECK(code == "TEST");
    return std::make_unique<BorrowedPeer>(network.link(1));
  })};
  host.open();
  guest.open();
  REQUIRE(host.host());
  CHECK(host.code() == "TEST");
  guest.entry().beginJoin();
  guest.entry().type("t-e", false);
  guest.entry().type("st", true);
  CHECK(guest.view() == CoopConnection::View::Joining);

  for (std::uint32_t tick = 0; tick < 20 && (!host.connected() || !guest.connected()); ++tick) {
    network.advance(dwe::net::Millis{10});
    host.tick(network.now());
    guest.tick(network.now());
  }
  CHECK(host.view() == CoopConnection::View::Connected);
  CHECK(guest.view() == CoopConnection::View::Connected);
  REQUIRE(host.link() != nullptr);
  CHECK(host.link()->remotePlayer() == dwe::game::coop::GuestPlayerId);
  host.close();
  guest.close();
}

TEST_CASE("cooperative connection validates the entered room code") {
  CoopConnection connection{
      roomDesc({}, [](std::string_view) { return std::unique_ptr<dwe::net::PeerLink>{}; })};
  connection.open();
  connection.entry().beginJoin();
  connection.entry().type("abc", true);
  CHECK(connection.view() == CoopConnection::View::JoinEntry);
  CHECK(connection.error() == "bad_code");
}

TEST_CASE("the lobby leaves the link to the gameplay bridge once play owns it") {
  // Remote player and partner drawn as bare shadows: CoopScreen::tick drained the link every frame,
  // also during play, so the guest never saw a host snapshot and the host never saw a guest
  // command.
  using namespace dwe::game::coop;
  dwe::net::LoopbackNetwork network{{}};
  CoopConnection hostRoom{roomDesc(
      [&](const std::optional<dwe::net::PublicHost>&) {
        return std::make_unique<BorrowedPeer>(network.link(0));
      },
      {})};
  CoopConnection guestRoom{roomDesc(
      {}, [&](std::string_view) { return std::make_unique<BorrowedPeer>(network.link(1)); })};
  hostRoom.open();
  guestRoom.open();
  REQUIRE(hostRoom.host());
  guestRoom.entry().beginJoin();
  guestRoom.entry().type("TEST", true);
  for (std::uint32_t tick = 0; tick < 20 && (!hostRoom.connected() || !guestRoom.connected());
       ++tick) {
    network.advance(dwe::net::Millis{10});
    hostRoom.tick(network.now());
    guestRoom.tick(network.now());
  }
  REQUIRE(hostRoom.connected());
  REQUIRE(guestRoom.connected());
  REQUIRE(hostRoom.link() != nullptr);
  REQUIRE(guestRoom.link() != nullptr);
  CHECK_FALSE(hostRoom.handover().linkInPlay());

  NetworkFieldController guestOnHost;
  NetworkFieldController unused;
  CoopGameplayBridge host{*hostRoom.link(), guestOnHost};
  CoopGameplayBridge guest{*guestRoom.link(), unused};
  hostRoom.handover().handLinkToPlay();
  guestRoom.handover().handLinkToPlay();
  // One game-loop frame on both peers, in CoopScreen::tick's order: the connection ticks, the
  // lobby reads the link unless play owns it, then the bridge polls.
  const auto frame = [&] {
    network.advance(dwe::net::Millis{50});
    for (CoopConnection* room : {&hostRoom, &guestRoom}) {
      room->tick(network.now());
      if (!room->handover().linkInPlay()) {
        while (room->link()->receive()) {
        }
      }
    }
    host.poll(network.now());
    guest.poll(network.now());
  };

  PlayerCommands walk;
  walk.sequence = 7;
  walk.field.stick = {0.0F, -1.0F};
  REQUIRE(guest.sendLocalField(walk));
  const Snapshot snapshot{
      .mapId = "field/main",
      .worldTick = 90,
      .acknowledgedCommand = 7,
      .entities = {{.networkId = 1, .owner = HostPlayerId, .role = EntityRole::Player, .x = 10},
                   {.networkId = 2, .owner = HostPlayerId, .role = EntityRole::Partner, .x = 20}}};
  REQUIRE(host.sendHostSnapshot(snapshot));
  frame();
  CHECK(guestOnHost.next(0).field.stick.y == -1.0F);
  const auto world = guest.hostView().presentedWorld(network.now());
  REQUIRE(world);
  CHECK(world.value_or(dwe::app::PresentedCoopWorld{}).entities.size() == 2);

  // Another room means another link: the bridge must drop the old one and the lobby reads again.
  const std::uint64_t played = hostRoom.handover().linkGeneration();
  hostRoom.close();
  CHECK(hostRoom.handover().linkGeneration() != played);
  CHECK_FALSE(hostRoom.handover().linkInPlay());
  hostRoom.open();
  REQUIRE(hostRoom.host());
  CHECK(hostRoom.handover().linkGeneration() != played);
  CHECK_FALSE(hostRoom.handover().linkInPlay());
  guestRoom.close();
}

TEST_CASE("the cooperative room's phase follows the link, the lobby and leaving") {
  using dwe::net::RoomPhase;
  dwe::net::LoopbackNetwork network{{}};
  std::optional<dwe::net::PublicHost> told;
  CoopConnection host{roomDesc(
      [&](const std::optional<dwe::net::PublicHost>& listing) {
        told = listing;
        return std::make_unique<BorrowedPeer>(network.link(0));
      },
      {})};
  CoopConnection guest{roomDesc(
      {}, [&](std::string_view) { return std::make_unique<BorrowedPeer>(network.link(1)); })};
  host.player().setPlayerName("  Ana*  ");
  host.player().setPlayerIcon("crown");
  guest.player().setPlayerName("Mika");
  CHECK(host.room() == nullptr);
  host.open();
  guest.open();
  REQUIRE(host.host(true));
  // A public room is listed with the host's name as the directory takes it, its icon and key.
  REQUIRE(told.has_value());
  const dwe::net::PublicHost listed = told.value_or(dwe::net::PublicHost{});
  CHECK(listed.name == "Ana");
  CHECK(listed.icon == "crown");
  CHECK(listed.compat == "coop-test-content");
  CHECK(listed.mode == "campaign");
  REQUIRE(guest.join("TEST"));
  REQUIRE(guest.room() != nullptr);
  CHECK(guest.room()->phase() == RoomPhase::Connecting);
  CHECK(guest.room()->code() == "TEST");
  CHECK(guest.code() == "TEST");
  for (std::uint32_t tick = 0; tick < 20 && (!host.connected() || !guest.connected()); ++tick) {
    network.advance(dwe::net::Millis{10});
    host.tick(network.now());
    guest.tick(network.now());
  }
  REQUIRE(host.room() != nullptr);
  CHECK(host.room()->hosting());
  CHECK(host.room()->code() == "TEST");
  CHECK(host.room()->phase() == RoomPhase::Connected);
  CHECK(guest.room()->phase() == RoomPhase::Connected);
  // Each knows the other's name: the host's reaches the guest with its welcome.
  CHECK(host.seating().remoteName() == "Mika");
  CHECK(guest.seating().remoteName() == "  Ana*  ");
  host.phase().markRoomReady(true);
  CHECK(host.room()->phase() == RoomPhase::Ready);
  host.phase().markRoomReady(false);
  CHECK(host.room()->phase() == RoomPhase::Connected);
  host.phase().markRoomPlaying();
  CHECK(host.room()->phase() == RoomPhase::Playing);
  // Playing never goes back to ready.
  host.phase().markRoomReady(true);
  CHECK(host.room()->phase() == RoomPhase::Playing);
  host.close();
  CHECK(host.room()->phase() == RoomPhase::Closed);
  CHECK_FALSE(host.room()->noticesPending());
  guest.close();
  CHECK(guest.room()->phase() == RoomPhase::Closed);
}

TEST_CASE("a host that leaves or closes its game is heard leaving, not as a dropped link (#416)") {
  using dwe::game::coop::LeaveReason;
  using dwe::game::coop::LinkPhase;
  const auto connect = [](dwe::net::LoopbackNetwork& network, CoopConnection& host,
                          CoopConnection& guest) {
    host.open();
    guest.open();
    REQUIRE(host.host());
    REQUIRE(guest.join("TEST"));
    for (std::uint32_t tick = 0; tick < 400 && (!host.connected() || !guest.connected()); ++tick) {
      network.advance(dwe::net::Millis{10});
      host.tick(network.now());
      guest.tick(network.now());
    }
    REQUIRE(host.connected());
    REQUIRE(guest.connected());
  };
  // Over a lossy route the transport stays until the goodbye went out.
  {
    dwe::net::LoopbackNetwork network{{.latency = dwe::net::Millis{30}, .lossPercent = 50}, 3};
    CoopConnection host{roomDesc(
        [&](const std::optional<dwe::net::PublicHost>&) {
          return std::make_unique<ClosingPeer>(network, 0);
        },
        {})};
    CoopConnection guest{roomDesc(
        {}, [&](std::string_view) { return std::make_unique<BorrowedPeer>(network.link(1)); })};
    connect(network, host, guest);
    const dwe::game::coop::CoopLink* heard = guest.link();
    host.close();
    CHECK_FALSE(host.phase().settled());
    for (int tick = 0; tick < 60; ++tick) {
      network.advance(dwe::net::Millis{10});
      host.phase().settle(network.now());
      guest.tick(network.now());
    }
    REQUIRE(guest.link() == heard);
    CHECK(heard->phase() == LinkPhase::Left);
    CHECK(heard->leaveReason() == LeaveReason::Quit);
    for (int tick = 0; tick < 120 && !host.phase().settled(); ++tick) {
      network.advance(dwe::net::Millis{10});
      host.phase().settle(network.now());
    }
    CHECK(host.phase().settled());
  }
  // A game that closes without leaving its room still says goodbye.
  {
    dwe::net::LoopbackNetwork network{{}};
    std::optional<CoopConnection> host{std::in_place,
                                       roomDesc(
                                           [&](const std::optional<dwe::net::PublicHost>&) {
                                             return std::make_unique<BorrowedPeer>(network.link(0));
                                           },
                                           {})};
    CoopConnection guest{roomDesc(
        {}, [&](std::string_view) { return std::make_unique<BorrowedPeer>(network.link(1)); })};
    connect(network, *host, guest);
    const dwe::game::coop::CoopLink* heard = guest.link();
    host.reset();
    network.advance(dwe::net::Millis{10});
    guest.tick(network.now());
    REQUIRE(guest.link() == heard);
    CHECK(heard->phase() == LinkPhase::Left);
  }
}

TEST_CASE("a cooperative room that cannot be made closes with the error") {
  CoopConnection connection{roomDesc(
      [](const std::optional<dwe::net::PublicHost>&) {
        return std::unique_ptr<dwe::net::PeerLink>{};
      },
      {})};
  connection.open();
  CHECK_FALSE(connection.host(false));
  CHECK(connection.view() == CoopConnection::View::Error);
  REQUIRE(connection.room() != nullptr);
  CHECK(connection.room()->phase() == dwe::net::RoomPhase::Closed);
  CHECK(connection.room()->closeReason() == "transport_unavailable");
}
