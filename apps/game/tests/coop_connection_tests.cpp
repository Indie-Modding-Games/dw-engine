#include <dwe/net/loopback.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <utility>

#include "coop_connection.hpp"
#include "coop_gameplay_bridge.hpp"

using namespace dwe::app;

namespace {
class BorrowedPeer final : public dwe::net::PeerLink {
public:
  explicit BorrowedPeer(dwe::net::PeerLink& peer) : peer_{&peer} {}
  void send(dwe::net::Lane lane, std::span<const std::uint8_t> bytes) override {
    peer_->send(lane, bytes);
  }
  std::optional<dwe::net::Bytes> receive(dwe::net::Lane lane) override {
    return peer_->receive(lane);
  }
  void poll(dwe::net::Millis now) override { peer_->poll(now); }
  dwe::net::PeerState state() const override { return peer_->state(); }
  dwe::net::PeerFailure failure() const override { return peer_->failure(); }
  std::optional<dwe::net::Millis> lastHeard() const override { return peer_->lastHeard(); }
  std::string roomCode() const override { return peer_->roomCode(); }

private:
  dwe::net::PeerLink* peer_;
};

// A host's link in a room of more seats: it carries the room's token, as the signaling server's
// room message does.
class SeatedPeer final : public dwe::net::PeerLink {
public:
  // `waits`: a seat no guest reaches, as the server keeps one waiting in a full room.
  // `found`, when given: whether a guest reached the seat yet.
  explicit SeatedPeer(dwe::net::PeerLink& peer,
                      std::vector<dwe::net::SeatsNotice>* notices = nullptr, bool waits = false,
                      std::function<bool()> found = {})
      : peer_{&peer}, notices_{notices}, waits_{waits}, found_{std::move(found)} {}
  void send(dwe::net::Lane lane, std::span<const std::uint8_t> bytes) override {
    peer_->send(lane, bytes);
  }
  std::optional<dwe::net::Bytes> receive(dwe::net::Lane lane) override {
    return peer_->receive(lane);
  }
  void poll(dwe::net::Millis now) override { peer_->poll(now); }
  dwe::net::PeerState state() const override { return peer_->state(); }
  dwe::net::PeerFailure failure() const override { return peer_->failure(); }
  std::optional<dwe::net::Millis> lastHeard() const override { return peer_->lastHeard(); }
  std::string roomCode() const override { return peer_->roomCode(); }
  std::string roomToken() const override { return "token"; }
  bool peerFound() const override { return found_ ? found_() : !waits_ && peer_->peerFound(); }
  void announceSeats(const dwe::net::SeatsNotice& notice) override {
    if (notices_ != nullptr) {
      notices_->push_back(notice);
    }
  }

private:
  dwe::net::PeerLink* peer_;
  std::vector<dwe::net::SeatsNotice>* notices_;
  bool waits_;
  std::function<bool()> found_;
};

// Closes its route when it goes, as a WebRTC link does.
class ClosingPeer final : public dwe::net::PeerLink {
public:
  ClosingPeer(dwe::net::LoopbackNetwork& network, std::size_t side)
      : network_{&network}, peer_{&network.link(side)} {}
  ClosingPeer(const ClosingPeer&) = delete;
  ClosingPeer& operator=(const ClosingPeer&) = delete;
  ClosingPeer(ClosingPeer&&) = delete;
  ClosingPeer& operator=(ClosingPeer&&) = delete;
  ~ClosingPeer() override { network_->cut(); }
  void send(dwe::net::Lane lane, std::span<const std::uint8_t> bytes) override {
    peer_->send(lane, bytes);
  }
  std::optional<dwe::net::Bytes> receive(dwe::net::Lane lane) override {
    return peer_->receive(lane);
  }
  void poll(dwe::net::Millis now) override { peer_->poll(now); }
  dwe::net::PeerState state() const override { return peer_->state(); }
  dwe::net::PeerFailure failure() const override { return peer_->failure(); }
  std::optional<dwe::net::Millis> lastHeard() const override { return peer_->lastHeard(); }
  std::string roomCode() const override { return peer_->roomCode(); }

private:
  dwe::net::LoopbackNetwork* network_;
  dwe::net::PeerLink* peer_;
};

dwe::game::coop::Identity identity() {
  return {.protocol = dwe::game::coop::ProtocolVersion,
          .gameVersion = "test",
          .contentHash = "content"};
}

CoopConnectionDesc roomDesc(
    std::function<std::unique_ptr<dwe::net::PeerLink>(const std::optional<dwe::net::PublicHost>&)>
        host,
    std::function<std::unique_ptr<dwe::net::PeerLink>(std::string_view)> join) {
  return {.identity = identity(),
          .configurationError = {},
          .host = std::move(host),
          .join = std::move(join),
          .seat = {},
          .seats = 2,
          .compat = "coop-test-content",
          .signalServer = {},
          .open = {}};
}
} // namespace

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
  guest.beginJoin();
  guest.type("t-e", false);
  guest.type("st", true);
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
  connection.beginJoin();
  connection.type("abc", true);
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
  guestRoom.beginJoin();
  guestRoom.type("TEST", true);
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
  CHECK_FALSE(hostRoom.linkInPlay());

  NetworkFieldController guestOnHost;
  NetworkFieldController unused;
  CoopGameplayBridge host{*hostRoom.link(), guestOnHost};
  CoopGameplayBridge guest{*guestRoom.link(), unused};
  hostRoom.handLinkToPlay();
  guestRoom.handLinkToPlay();
  // One game-loop frame on both peers, in CoopScreen::tick's order: the connection ticks, the
  // lobby reads the link unless play owns it, then the bridge polls.
  const auto frame = [&] {
    network.advance(dwe::net::Millis{50});
    for (CoopConnection* room : {&hostRoom, &guestRoom}) {
      room->tick(network.now());
      if (!room->linkInPlay()) {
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
  const auto world = guest.presentedWorld(network.now());
  REQUIRE(world);
  CHECK(world->entities.size() == 2);

  // Another room means another link: the bridge must drop the old one and the lobby reads again.
  const std::uint64_t played = hostRoom.linkGeneration();
  hostRoom.close();
  CHECK(hostRoom.linkGeneration() != played);
  CHECK_FALSE(hostRoom.linkInPlay());
  hostRoom.open();
  REQUIRE(hostRoom.host());
  CHECK(hostRoom.linkGeneration() != played);
  CHECK_FALSE(hostRoom.linkInPlay());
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
  host.setPlayerName("  Ana*  ");
  host.setPlayerIcon("crown");
  guest.setPlayerName("Mika");
  CHECK(host.room() == nullptr);
  host.open();
  guest.open();
  REQUIRE(host.host(true));
  // A public room is listed with the host's name as the directory takes it, its icon and key.
  REQUIRE(told.has_value());
  CHECK(told->name == "Ana");
  CHECK(told->icon == "crown");
  CHECK(told->compat == "coop-test-content");
  CHECK(told->mode == "campaign");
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
  CHECK(host.remoteName() == "Mika");
  CHECK(guest.remoteName() == "  Ana*  ");
  host.markRoomReady(true);
  CHECK(host.room()->phase() == RoomPhase::Ready);
  host.markRoomReady(false);
  CHECK(host.room()->phase() == RoomPhase::Connected);
  host.markRoomPlaying();
  CHECK(host.room()->phase() == RoomPhase::Playing);
  // Playing never goes back to ready.
  host.markRoomReady(true);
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
    CHECK_FALSE(host.settled());
    for (int tick = 0; tick < 60; ++tick) {
      network.advance(dwe::net::Millis{10});
      host.settle(network.now());
      guest.tick(network.now());
    }
    REQUIRE(guest.link() == heard);
    CHECK(heard->phase() == LinkPhase::Left);
    CHECK(heard->leaveReason() == LeaveReason::Quit);
    for (int tick = 0; tick < 120 && !host.settled(); ++tick) {
      network.advance(dwe::net::Millis{10});
      host.settle(network.now());
    }
    CHECK(host.settled());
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

namespace {

// A host with seats for four and three guests, each over a loopback network of its own (the
// signaling server pairs each guest with one of the host's links); the fourth network serves the
// seat the host keeps waiting once the room is full.
struct FourSeats {
  std::array<std::unique_ptr<dwe::net::LoopbackNetwork>, 4> networks;
  std::unique_ptr<CoopConnection> host;
  std::array<std::unique_ptr<CoopConnection>, 3> guests;
  std::vector<std::string> seatsAsked;
  std::vector<dwe::net::SeatsNotice> notices;

  FourSeats() {
    for (auto& network : networks) {
      network = std::make_unique<dwe::net::LoopbackNetwork>(dwe::net::LinkConditions{});
    }
    CoopConnectionDesc desc = roomDesc(
        [this](const std::optional<dwe::net::PublicHost>&) {
          return std::make_unique<SeatedPeer>(networks[0]->link(0));
        },
        {});
    desc.seat = [this](std::string_view code, std::string_view token, int taken) {
      seatsAsked.push_back(std::format("{}/{}/{}", code, token, taken));
      return std::make_unique<SeatedPeer>(
          networks[std::min(seatsAsked.size(), networks.size() - 1)]->link(0), &notices,
          seatsAsked.size() >= guests.size());
    };
    desc.seats = 4;
    host = std::make_unique<CoopConnection>(std::move(desc));
    for (std::size_t index = 0; index < guests.size(); ++index) {
      guests[index] =
          std::make_unique<CoopConnection>(roomDesc({}, [this, index](std::string_view) {
            return std::make_unique<BorrowedPeer>(networks[index]->link(1));
          }));
    }
  }

  void run(std::uint32_t ticks) {
    for (std::uint32_t tick = 0; tick < ticks; ++tick) {
      for (auto& network : networks) {
        network->advance(dwe::net::Millis{10});
      }
      const dwe::net::Millis now = networks[0]->now();
      host->tick(now);
      for (auto& guest : guests) {
        guest->tick(now);
      }
    }
  }
};

} // namespace

TEST_CASE("a host seats three guests in one room, each with its own player id (#352)") {
  FourSeats room;
  room.host->open();
  REQUIRE(room.host->host());
  CHECK(room.host->seats() == 4);
  for (auto& guest : room.guests) {
    guest->open();
    REQUIRE(guest->join("TEST"));
  }
  room.run(30);
  CHECK(room.host->view() == CoopConnection::View::Connected);
  const auto in = room.host->guests();
  REQUIRE(in.size() == 3);
  for (std::size_t index = 0; index < in.size(); ++index) {
    CHECK(in[index].id == index + 1);
  }
  std::set<dwe::game::coop::PlayerId> given;
  for (auto& guest : room.guests) {
    REQUIRE(guest->connected());
    given.insert(guest->link()->localPlayer());
  }
  CHECK(given == std::set<dwe::game::coop::PlayerId>{1, 2, 3});
  // The host asked the server for its next seats with the room's code and token, and keeps one
  // waiting once full: the server forgets a room with no host socket.
  REQUIRE(room.seatsAsked.size() == 3);
  CHECK(room.seatsAsked.front().starts_with("TEST/token/"));
  CHECK(room.seatsAsked.back() == "TEST/token/3");

  // The second guest leaves the lobby: the others stay, the room goes on and offers its seat again.
  const dwe::game::coop::PlayerId leaving = room.guests[1]->link()->localPlayer();
  room.notices.clear();
  room.guests[1]->close();
  room.run(5);
  CHECK(room.host->view() == CoopConnection::View::Connected);
  const auto left = room.host->guests();
  REQUIRE(left.size() == 2);
  CHECK(std::ranges::none_of(
      left, [&](const CoopConnection::Guest& guest) { return guest.id == leaving; }));
  CHECK(room.guests[0]->connected());
  CHECK(room.guests[2]->connected());
  CHECK(room.seatsAsked.size() == 3);
  REQUIRE_FALSE(room.notices.empty());
  CHECK(room.notices.back().taken == 2);
  room.host->close();
}

TEST_CASE("a started room of four waits for players once its last guest went (#356)") {
  FourSeats room;
  room.host->open();
  REQUIRE(room.host->host());
  room.guests[0]->open();
  REQUIRE(room.guests[0]->join("TEST"));
  room.guests[1]->open();
  REQUIRE(room.guests[1]->join("TEST"));
  room.run(30);
  REQUIRE(room.host->guests().size() == 2);
  room.host->markRoomPlaying();
  room.host->handLinkToPlay();
  for (const CoopConnection::Guest& guest : room.host->guests()) {
    CHECK(room.host->linkInPlay(guest.generation));
  }
  room.guests[0]->close();
  room.run(5);
  // One guest still plays: the host's game goes on with it.
  CHECK(room.host->view() == CoopConnection::View::Connected);
  REQUIRE(room.host->guests().size() == 1);
  room.guests[1]->close();
  room.run(5);
  // Nobody is left, but the game takes players: the room waits for them, both seats held.
  CHECK(room.host->view() == CoopConnection::View::Hosting);
  CHECK(room.host->held() == std::vector<dwe::game::coop::PlayerId>{1, 2});
  room.host->close();
}

namespace {

// A host with seats for four whose game goes on taking players (#356): every link the host opens
// is a loopback network of its own, and a guest joining takes the newest one no guest took yet
// (the signaling server pairs it with the host's waiting link).
struct PlayRoom {
  std::vector<std::unique_ptr<dwe::net::LoopbackNetwork>> networks;
  std::vector<bool> taken;
  std::unique_ptr<CoopConnection> host;
  std::vector<std::unique_ptr<CoopConnection>> guests;
  std::vector<dwe::net::SeatsNotice> notices;
  dwe::net::Millis now{0};
  // Its seats wait for a guest one at a time, as the server's do.
  bool oneSeatWaits = false;

  explicit PlayRoom(std::size_t players, bool oneSeatWaits = false) : oneSeatWaits{oneSeatWaits} {
    CoopConnectionDesc desc =
        roomDesc([this](const std::optional<dwe::net::PublicHost>&) { return seat(); }, {});
    desc.seat = [this](std::string_view, std::string_view, int) { return seat(); };
    desc.seats = 4;
    host = std::make_unique<CoopConnection>(std::move(desc));
    host->setPlayerName("Mika");
    for (std::size_t index = 0; index < players; ++index) {
      add(std::format("Guest{}", index + 1));
    }
  }

  std::unique_ptr<dwe::net::PeerLink> seat() {
    networks.push_back(std::make_unique<dwe::net::LoopbackNetwork>(dwe::net::LinkConditions{}));
    taken.push_back(false);
    // The new network's clock catches up with the room's (the links read their time from it).
    if (now.count() > 0) {
      networks.back()->advance(now);
    }
    if (!oneSeatWaits) {
      return std::make_unique<SeatedPeer>(networks.back()->link(0), &notices);
    }
    return std::make_unique<SeatedPeer>(
        networks.back()->link(0), &notices, false,
        [this, index = taken.size() - 1] { return static_cast<bool>(taken[index]); });
  }

  // The far end of the host's waiting seat, for a guest link a test drives by hand.
  dwe::net::PeerLink& freeSeat() {
    for (std::size_t index = taken.size(); index-- > 0;) {
      if (!taken[index]) {
        taken[index] = true;
        return networks[index]->link(1);
      }
    }
    FAIL("no waiting seat");
    return networks.front()->link(1);
  }

  CoopConnection& add(std::string name) {
    guests.push_back(std::make_unique<CoopConnection>(roomDesc({}, [this](std::string_view) {
      for (std::size_t index = taken.size(); index-- > 0;) {
        if (!taken[index]) {
          taken[index] = true;
          return std::unique_ptr<dwe::net::PeerLink>{
              std::make_unique<BorrowedPeer>(networks[index]->link(1))};
        }
      }
      return std::unique_ptr<dwe::net::PeerLink>{};
    })));
    guests.back()->setPlayerName(std::move(name));
    guests.back()->open();
    return *guests.back();
  }

  void run(std::uint32_t ticks, dwe::net::Millis step = dwe::net::Millis{10}) {
    for (std::uint32_t tick = 0; tick < ticks; ++tick) {
      now += step;
      for (auto& network : networks) {
        network->advance(step);
      }
      host->tick(now);
      for (auto& guest : guests) {
        guest->tick(now);
      }
    }
  }

  // Hosts, lets the first guests in and starts the game.
  void start() {
    host->open();
    REQUIRE(host->host());
    for (auto& guest : guests) {
      REQUIRE(guest->join("TEST"));
      run(10);
    }
    run(10);
    REQUIRE(host->guests().size() == guests.size());
    host->markRoomPlaying();
    host->handLinkToPlay();
  }
};

} // namespace

TEST_CASE("a game under way takes a late joiner through its waiting seat (#356)") {
  PlayRoom room{1};
  room.start();
  CHECK(room.host->playing());
  CoopConnection& late = room.add("Leo");
  REQUIRE(late.join("TEST"));
  room.run(20);
  REQUIRE(late.connected());
  CHECK(late.link()->localPlayer() == 2);
  CHECK(late.link()->remoteName() == "Mika");
  const auto in = room.host->guests();
  REQUIRE(in.size() == 2);
  CHECK(in.back().id == 2);
  CHECK(in.back().link->remoteName() == "Leo");
  // The first guest's link still belongs to the game; the late one's waits for its start.
  CHECK(room.host->linkInPlay(in.front().generation));
  CHECK_FALSE(room.host->linkInPlay(in.back().generation));
}

TEST_CASE("a guest that drops out of the game comes back to its own seat and id (#356)") {
  PlayRoom room{2};
  room.start();
  CoopConnection& ana = *room.guests[0];
  const auto key = ana.link()->seatKey();
  CHECK(key != 0);
  ana.close();
  room.run(5);
  // Its seat waits for it: the other guest plays on, and a new player gets the next free id.
  CHECK(room.host->view() == CoopConnection::View::Connected);
  CHECK(room.host->held() == std::vector<dwe::game::coop::PlayerId>{1});
  CoopConnection& leo = room.add("Leo");
  REQUIRE(leo.join("TEST"));
  room.run(20);
  REQUIRE(leo.connected());
  CHECK(leo.link()->localPlayer() == 3);
  // Back with the same code: its seat key asks for its seat, and it gets player 1 again.
  REQUIRE(ana.join("TEST"));
  CHECK(ana.returning());
  room.run(20);
  REQUIRE(ana.connected());
  CHECK(ana.link()->localPlayer() == 1);
  CHECK(ana.link()->seatKey() == key);
  CHECK(room.host->held().empty());
  CHECK(room.host->guests().size() == 3);
}

TEST_CASE("a player coming back without its seat key (another machine) joins as a new player") {
  PlayRoom room{2};
  room.start();
  room.guests[1]->close();
  room.run(5);
  CHECK(room.host->held() == std::vector<dwe::game::coop::PlayerId>{2});
  // A new connection (no seat key) with the same profile name: the name alone gives no seat back,
  // so another player called the same cannot take it.
  CoopConnection& again = room.add("Guest2");
  REQUIRE(again.join("TEST"));
  CHECK_FALSE(again.returning());
  room.run(20);
  REQUIRE(again.connected());
  CHECK(again.link()->localPlayer() == 3);
  CHECK(room.host->held() == std::vector<dwe::game::coop::PlayerId>{2});
}

TEST_CASE("a restarted guest gets into a full room at once: the held seat is never full (#444)") {
  PlayRoom room{3};
  room.start();
  room.guests[0]->close();
  room.run(5);
  REQUIRE(room.host->held() == std::vector<dwe::game::coop::PlayerId>{1});
  CoopConnection& again = room.add("Guest1");
  REQUIRE(again.join("TEST"));
  room.run(20);
  REQUIRE(again.connected());
  CHECK(again.link()->localPlayer() == 1);
  CHECK(room.host->held().empty());
  CHECK(room.host->guests().size() == 3);
}

TEST_CASE("a guest's seat ticket survives a restart and takes it back to its seat (#444)") {
  PlayRoom room{2};
  room.start();
  CoopConnection& ana = *room.guests[0];
  REQUIRE(ana.seatTicket().has_value());
  const std::string kept = seatTicketText(*ana.seatTicket());
  ana.close();
  room.run(5);
  CoopConnection& again = room.add("Guest1");
  const auto ticket = parseSeatTicket(kept);
  REQUIRE(ticket.has_value());
  CHECK(ticket == ana.seatTicket());
  again.restoreSeatTicket(*ticket);
  REQUIRE(again.join("TEST"));
  CHECK(again.returning());
  room.run(20);
  REQUIRE(again.connected());
  CHECK(again.link()->localPlayer() == 1);
  CHECK(room.host->held().empty());
  CHECK_FALSE(parseSeatTicket("TEST").has_value());
  CHECK_FALSE(parseSeatTicket("TEST:zz").has_value());
  CHECK_FALSE(parseSeatTicket(":12").has_value());
}

TEST_CASE("a guest back with its seat key before the host saw it drop takes its seat over") {
  PlayRoom room{2};
  room.start();
  CoopConnection& ana = *room.guests[0];
  const auto key = ana.link()->seatKey();
  REQUIRE(key != 0);
  // Its old link still looks alive to the host when the new one says hello with the key.
  auto back = dwe::game::coop::CoopLink::guest(room.freeSeat(), identity(), "Guest1", {}, key);
  for (int tick = 0; tick < 20; ++tick) {
    room.run(1);
    back.poll(room.now);
  }
  REQUIRE(back.phase() == dwe::game::coop::LinkPhase::Ready);
  CHECK(back.localPlayer() == 1);
  CHECK(back.seatKey() == key);
  // The old link was told to go, and the seat is not held for anyone else.
  CHECK(ana.link()->phase() != dwe::game::coop::LinkPhase::Ready);
  CHECK(room.host->held().empty());
  const auto in = room.host->guests();
  REQUIRE(in.size() == 2);
  CHECK(std::ranges::count(in, dwe::game::coop::PlayerId{1}, &CoopConnection::Guest::id) == 1);
}

TEST_CASE("a game closed to new players turns them away and still lets its own come back") {
  PlayRoom room{1, true};
  room.start();
  room.host->setOpenToNewPlayers(false);
  room.run(5);
  CoopConnection& stranger = room.add("Leo");
  REQUIRE(stranger.join("TEST"));
  room.run(20);
  CHECK(stranger.view() == CoopConnection::View::Error);
  CHECK(stranger.error() == "room_closed");
  CoopConnection& ana = *room.guests[0];
  ana.close();
  room.run(5);
  REQUIRE(ana.join("TEST"));
  room.run(20);
  REQUIRE(ana.connected());
  CHECK(ana.link()->localPlayer() == 1);
}

TEST_CASE("a host tells the server its guests again once a seat ends without a guest getting in") {
  PlayRoom room{1, true};
  room.start();
  room.host->setOpenToNewPlayers(false);
  room.run(5);
  CoopConnection& stranger = room.add("Leo");
  REQUIRE(stranger.join("TEST"));
  // The host's next seat opens while the stranger's link still connects (the server counts that
  // pair as a guest once both said done).
  const std::size_t seats = room.networks.size();
  for (int tick = 0; tick < 20 && room.networks.size() == seats; ++tick) {
    room.run(1);
  }
  REQUIRE(room.networks.size() == seats + 1);
  REQUIRE(stranger.view() != CoopConnection::View::Error);
  const std::size_t told = room.notices.size();
  room.run(20);
  REQUIRE(stranger.view() == CoopConnection::View::Error);
  REQUIRE(room.notices.size() > told);
  CHECK(room.notices.back().taken == 1);
  CHECK(room.notices.back().playing);
}

TEST_CASE("a seat held past the grace is free again, and a room of two still closes its seats") {
  PlayRoom room{1};
  room.start();
  room.guests[0]->close();
  room.run(5);
  CHECK(room.host->held().size() == 1);
  room.run(static_cast<std::uint32_t>(CoopRejoinGrace.count() / 1000) + 2, dwe::net::Millis{1000});
  CHECK(room.host->held().empty());
  CHECK(room.host->view() == CoopConnection::View::Hosting);

  // A room of two (no seats to open) still ends once its game started and its guest went.
  dwe::net::LoopbackNetwork network{{}};
  CoopConnection two{roomDesc(
      [&](const std::optional<dwe::net::PublicHost>&) {
        return std::make_unique<BorrowedPeer>(network.link(0));
      },
      {})};
  CoopConnection guest{roomDesc(
      {}, [&](std::string_view) { return std::make_unique<BorrowedPeer>(network.link(1)); })};
  two.open();
  REQUIRE(two.host());
  REQUIRE(guest.join("TEST"));
  for (int tick = 0; tick < 20; ++tick) {
    network.advance(dwe::net::Millis{10});
    two.tick(network.now());
    guest.tick(network.now());
  }
  REQUIRE(two.connected());
  two.markRoomPlaying();
  guest.close();
  for (int tick = 0; tick < 5; ++tick) {
    network.advance(dwe::net::Millis{10});
    two.tick(network.now());
  }
  CHECK(two.view() == CoopConnection::View::Error);
  CHECK(two.held().empty());
}
