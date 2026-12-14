#include <CoopLink.hpp>
#include <CoopProfileTransfer.hpp>
#include <CoopProtocol.hpp>
#include <NetLoopback.hpp>
#include <NetWire.hpp>
#include <PeerLink.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "support/coop_pair.hpp"

using namespace dwe::game::coop;
using dwe::game::coop::test::CoopPair;
using dwe::game::coop::test::CoopPairDesc;
using dwe::game::coop::test::pairIdentity;
namespace net = dwe::net;

namespace {

// Polls a host and a guest until the guest is out of the handshake, at most eight steps.
void pollHandshake(net::LoopbackNetwork& network, CoopLink& host, CoopLink& guest) {
  for (int poll = 0; poll < 8 && guest.phase() == LinkPhase::Connecting; ++poll) {
    network.advance(net::Millis{1});
    host.poll(network.now());
    guest.poll(network.now());
  }
}

// A host and a guest that greeted each other.
struct ReadyPair : CoopPair {
  ReadyPair() { REQUIRE(connect()); }
};

} // namespace

TEST_CASE_FIXTURE(ReadyPair, "each side sends only its own lobby, sync watch and sync report") {
  REQUIRE(host().send(Message{Lobby{.capacity = 3,
                                    .seats = {LobbySeat{.id = 0, .name = "Host"}},
                                    .playing = false,
                                    .open = true,
                                    .difficulty = CoopDifficulty::Hard}}));
  REQUIRE(host().send(Message{SyncWatch{.on = true}}));
  REQUIRE(guest().send(Message{SyncReport{.sequence = 1}}));
  pump(5, net::Millis{10});
  const auto lobby = guest().receive();
  REQUIRE(lobby);
  REQUIRE(std::holds_alternative<Lobby>(*lobby));
  CHECK(std::get<Lobby>(*lobby).difficulty == CoopDifficulty::Hard);
  CHECK(guest().receive() == std::optional<Message>{Message{SyncWatch{.on = true}}});
  CHECK(host().receive() == std::optional<Message>{Message{SyncReport{.sequence = 1}}});
  CHECK_FALSE(guest().send(Message{
      Lobby{.capacity = 2, .seats = {LobbySeat{.id = 0}}, .playing = false, .open = true}}));
  CHECK_FALSE(guest().send(Message{SyncWatch{.on = false}}));
  CHECK_FALSE(host().send(Message{SyncReport{.sequence = 2}}));
}

TEST_CASE_FIXTURE(ReadyPair, "each side sends only its own shared world, roam and lead messages") {
  // changes and answers to the guest().
  const Message change{
      WorldChange{.revision = 1, .origin = 0, .ask = 0, .mapId = "m", .edits = {}}};
  const Message claim{
      ItemClaim{.claim = 1, .kind = ClaimKind::Chest, .key = 3, .id = 0, .mapId = "m"}};
  CHECK(guest().send(Message{WorldAsk{.ask = 1, .seen = 0, .mapId = "m", .edits = {}}}));
  CHECK(guest().send(claim));
  CHECK(host().send(change));
  CHECK(host().send(Message{ClaimAnswer{.claim = 1, .granted = true}}));
  CHECK_FALSE(guest().send(change));
  CHECK_FALSE(host().send(claim));
  const Message pileAsk{
      PileAsk{.ask = 1, .action = PileAction::Eat, .mapId = "m", .x = 1, .y = 2, .size = 0}};
  const Message piles{PoopPiles{.mapId = "m", .restart = false, .piles = {}}};
  CHECK(guest().send(pileAsk));
  CHECK(host().send(piles));
  CHECK(host().send(Message{PileAnswer{.ask = 1, .granted = false, .size = 0}}));
  CHECK_FALSE(guest().send(piles));
  CHECK_FALSE(host().send(pileAsk));
  // Free roam's relays come from the host only (#450).
  const Message mapPlayers{MapPlayers{.mapId = "m", .players = {}}};
  const Message mapEdits{MapEdits{.mapId = "m", .edits = {}}};
  CHECK(host().send(mapPlayers));
  CHECK(host().send(mapEdits));
  CHECK_FALSE(guest().send(mapPlayers));
  CHECK_FALSE(guest().send(mapEdits));
  // A map lead's NPCs and ground go both ways through the host; a taken item only to the lead.
  const Message leadNpcs{LeadNpcs{.mapId = "m", .lead = 1, .tick = 1, .npcs = {}}};
  const Message gone{NpcsGone{.mapId = "m", .slots = {2}}};
  const Message ground{GroundItems{.mapId = "m", .mapSerial = 1, .items = {}}};
  const Message taken{GroundTaken{.mapId = "m", .slot = 1, .id = 3}};
  CHECK(guest().send(leadNpcs));
  CHECK(guest().send(gone));
  CHECK(guest().send(ground));
  CHECK(host().send(leadNpcs));
  CHECK(host().send(gone));
  CHECK(host().send(taken));
  CHECK_FALSE(guest().send(taken));
  // A map lead's battle goes both ways through the host().
  const Message leadBattle{LeadBattle{
      .peer = 2,
      .message = BattleAction{
          .battle = 1, .kind = BattleActionKind::ThrowItem, .value = 1, .item = "Meat"}}};
  CHECK(guest().send(leadBattle));
  CHECK(host().send(leadBattle));
  // «Go to» is a guest's ask; the host answers with a correction.
  CHECK(guest().send(Message{TravelAsk{.to = 2}}));
  CHECK_FALSE(host().send(Message{TravelAsk{.to = 2}}));
}

TEST_CASE("guest full-save profile chunks assemble out of order and accept exact retries") {
  ProfileAssembler assembler;
  REQUIRE(assembler.begin(44, 3, ProfilePayloadKind::GuestSave));
  const ProfileChunk second{.transferId = 44, .index = 1, .count = 3, .bytes = {3}};
  const auto partial = assembler.push(second);
  REQUIRE(partial);
  CHECK_FALSE(partial->has_value());
  CHECK(assembler.receivedBytes() == 1);

  const auto retry = assembler.push(second);
  REQUIRE(retry);
  CHECK_FALSE(retry->has_value());
  CHECK(assembler.receivedBytes() == 1);

  REQUIRE(assembler.push(ProfileChunk{.transferId = 44, .index = 0, .count = 3, .bytes = {1, 2}}));
  const auto complete =
      assembler.push(ProfileChunk{.transferId = 44, .index = 2, .count = 3, .bytes = {4, 5}});
  REQUIRE(complete);
  REQUIRE(complete->has_value());
  CHECK(**complete == dwe::net::Bytes{1, 2, 3, 4, 5});
  CHECK(assembler.complete());
  CHECK(assembler.receivedBytes() == 5);

  const auto completedRetry = assembler.push(second);
  REQUIRE(completedRetry);
  REQUIRE(completedRetry->has_value());
  CHECK(**completedRetry == dwe::net::Bytes{1, 2, 3, 4, 5});
}

TEST_CASE("guest full-save profile rejects conflicts, invalid lengths, and wrong transfers") {
  ProfileAssembler assembler;
  CHECK_FALSE(assembler.begin(0, 1, ProfilePayloadKind::GuestSave));
  CHECK_FALSE(assembler.begin(1, MaxProfileChunks + 1, ProfilePayloadKind::GuestSave));
  CHECK_FALSE(assembler.begin(1, 1, static_cast<ProfilePayloadKind>(255)));
  REQUIRE(assembler.begin(7, 2, ProfilePayloadKind::GuestSave));

  CHECK_FALSE(assembler.push(ProfileChunk{.transferId = 8, .index = 0, .count = 2, .bytes = {1}}));
  CHECK_FALSE(assembler.push(ProfileChunk{.transferId = 7,
                                          .index = 0,
                                          .count = 2,
                                          .kind = ProfilePayloadKind::HostSave,
                                          .bytes = {1}}));
  REQUIRE(assembler.push(ProfileChunk{.transferId = 7, .index = 0, .count = 2, .bytes = {1}}));
  CHECK_FALSE(assembler.push(ProfileChunk{.transferId = 7, .index = 0, .count = 2, .bytes = {2}}));
  CHECK_FALSE(assembler.push(ProfileChunk{.transferId = 7, .index = 2, .count = 2, .bytes = {3}}));
  CHECK_FALSE(assembler.push(
      ProfileChunk{.transferId = 7,
                   .index = 1,
                   .count = 2,
                   .bytes = std::vector<std::uint8_t>(MaxProfileChunkBytes + 1, 0)}));

  ProfileChunk oversized{.transferId = 9,
                         .index = 0,
                         .count = 1,
                         .bytes = std::vector<std::uint8_t>(MaxProfileChunkBytes + 1, 0)};
  CHECK_FALSE(decode(encode(Message{oversized})));
}

TEST_CASE("cooperative link validates identity and exchanges commands") {
  CoopPair pair;
  pair.pump();
  CoopLink& host = pair.host();
  CoopLink& guest = pair.guest();
  net::LoopbackNetwork& network = pair.network();
  CHECK(host.phase() == LinkPhase::Ready);
  CHECK(guest.phase() == LinkPhase::Ready);
  CHECK(host.remotePlayer() == GuestPlayerId);
  CHECK(guest.remotePlayer() == HostPlayerId);

  const Commands command{.sequence = 1,
                         .field = {.stickX = 120, .run = true, .moveTarget = std::nullopt}};
  REQUIRE(guest.send(Message{command}));
  network.advance(net::Millis{1});
  host.poll(network.now());
  const auto received = host.receive();
  REQUIRE(received);
  if (!received) {
    return;
  }
  CHECK(std::get<Commands>(*received) == command);
  // A reliable message leaves on its sender's poll (net::ChannelPeerLink), not on send.
  REQUIRE(guest.send(Message{Ready{.ready = true}}));
  guest.poll(network.now());
  network.advance(net::Millis{1});
  host.poll(network.now());
  const auto ready = host.receive();
  REQUIRE(ready);
  if (!ready) {
    return;
  }
  CHECK(std::get<Ready>(*ready).ready);
  CHECK_FALSE(host.send(Message{command}));
  CHECK_FALSE(host.send(Message{Ready{.ready = true}}));
  CHECK_FALSE(guest.send(Message{Snapshot{.mapId = "city/field", .entities = {}}}));
  CHECK(host.send(Message{Snapshot{.mapId = "city/field", .entities = {}}}));
  Snapshot oversizedSnapshot{.mapId = std::string(255, 'm'), .entities = {}};
  for (std::size_t i = 0; i <= MaxSnapshotEntities; ++i) {
    oversizedSnapshot.entities.push_back(EntityState{.networkId = static_cast<std::uint16_t>(i)});
  }
  CHECK_FALSE(host.send(Message{oversizedSnapshot}));
  guest.leave();
  network.advance(net::Millis{1});
  host.poll(network.now());
  CHECK(host.phase() == LinkPhase::Left);
}

TEST_CASE("cooperative link rejects incompatible game content") {
  net::LoopbackNetwork network({});
  Identity guestIdentity = pairIdentity();
  guestIdentity.contentHash = "different-content";
  CoopLink host = CoopLink::host(network.link(0), pairIdentity());
  CoopLink guest = CoopLink::guest(network.link(1), guestIdentity, "Guest");
  pollHandshake(network, host, guest);
  CHECK(host.phase() == LinkPhase::Rejected);
  CHECK(host.failure() == LinkFailure::ContentMismatch);
  CHECK(guest.phase() == LinkPhase::Rejected);
  CHECK(guest.failure() == LinkFailure::ContentMismatch);
}

TEST_CASE("cooperative link rejects another species catalog and lets an unknown one in") {
  const auto handshake = [](std::string hostCatalog, std::string guestCatalog) {
    net::LoopbackNetwork network({});
    CoopLink host = CoopLink::host(network.link(0), pairIdentity(), {}, {}, GuestPlayerId,
                                   std::move(hostCatalog));
    CoopLink guest =
        CoopLink::guest(network.link(1), pairIdentity(), "Guest", {}, 0, std::move(guestCatalog));
    pollHandshake(network, host, guest);
    return guest.failure();
  };
  CHECK(handshake("catalog-a", "catalog-b") == LinkFailure::ContentMismatch);
  CHECK(handshake("catalog-a", "catalog-a") == LinkFailure::None);
  CHECK(handshake("catalog-a", "") == LinkFailure::None);
}

TEST_CASE("cooperative handshake and silence timeouts end the link") {
  {
    net::LoopbackNetwork network({});
    CoopLink guest = CoopLink::guest(network.link(1), pairIdentity(), "Guest");
    guest.poll(network.now());
    network.advance(net::Millis{10000});
    guest.poll(network.now());
    CHECK(guest.phase() == LinkPhase::Failed);
    CHECK(guest.failure() == LinkFailure::NoAnswer);
  }
  {
    CoopPair pair;
    pair.pump();
    CoopLink& guest = pair.guest();
    REQUIRE(guest.phase() == LinkPhase::Ready);
    // The host goes without a word: nothing more comes.
    pair.cut();
    pair.network().advance(net::Millis{8000});
    guest.poll(pair.now());
    CHECK(guest.phase() == LinkPhase::Failed);
    CHECK(guest.failure() == LinkFailure::Silence);
  }
}

namespace {

// A transport whose incoming messages and state the test sets.
class ScriptedPeer final : public net::PeerLink {
public:
  void send(net::Lane /*lane*/, std::span<const std::uint8_t> /*message*/) override {}
  std::optional<net::Bytes> receive(net::Lane lane) override {
    auto& queue = lane == net::Lane::Reliable ? reliable : unreliable;
    if (queue.empty()) {
      return std::nullopt;
    }
    net::Bytes bytes = std::move(queue.front());
    queue.erase(queue.begin());
    return bytes;
  }
  void poll(net::Millis /*now*/) override {}
  [[nodiscard]] net::PeerState state() const override { return peerState; }
  [[nodiscard]] net::PeerFailure failure() const override {
    return peerState == net::PeerState::Failed ? net::PeerFailure::Closed : net::PeerFailure::None;
  }
  [[nodiscard]] std::optional<net::Millis> lastHeard() const override { return net::Millis{0}; }

  std::vector<net::Bytes> reliable;
  std::vector<net::Bytes> unreliable;
  net::PeerState peerState = net::PeerState::Open;
};

net::Bytes welcome() {
  return encode(Message{Welcome{.identity = pairIdentity(),
                                .accepted = true,
                                .assignedPlayer = GuestPlayerId,
                                .reason = RejectReason::None,
                                .sessionId = 1,
                                .hostName = "Host",
                                .seatKey = 0}});
}

// A guest the scripted host just welcomed.
struct WelcomedGuest {
  WelcomedGuest() {
    peer.reliable.push_back(welcome());
    guest.poll(net::Millis{1});
    REQUIRE(guest.phase() == LinkPhase::Ready);
  }

  ScriptedPeer peer;
  CoopLink guest = CoopLink::guest(peer, pairIdentity(), "Guest");
};

} // namespace

TEST_CASE("a link keeps how it ended whatever its transport does next") {
  SUBCASE("the host's goodbye and the closing transport in one poll read as the host leaving") {
    WelcomedGuest side;
    ScriptedPeer& peer = side.peer;
    CoopLink& guest = side.guest;
    peer.reliable.push_back(encode(Message{Leave{LeaveReason::Quit}}));
    peer.peerState = net::PeerState::Failed;
    guest.poll(net::Millis{2});
    CHECK(guest.phase() == LinkPhase::Left);
    CHECK(guest.leaveReason() == LeaveReason::Quit);
    guest.poll(net::Millis{3});
    CHECK(guest.phase() == LinkPhase::Left);
    CHECK(guest.failure() == LinkFailure::None);
  }
  SUBCASE("a damaged message ends the link; a goodbye after it changes nothing") {
    WelcomedGuest side;
    ScriptedPeer& peer = side.peer;
    CoopLink& guest = side.guest;
    peer.reliable.push_back(net::Bytes{WelcomeKind});
    peer.reliable.push_back(encode(Message{Leave{LeaveReason::Quit}}));
    guest.poll(net::Millis{2});
    CHECK(guest.phase() == LinkPhase::Failed);
    CHECK(guest.failure() == LinkFailure::Damaged);
    CHECK_FALSE(guest.leaveReason());
  }
  SUBCASE("a refused guest keeps the host's reason") {
    ScriptedPeer peer;
    CoopLink guest = CoopLink::guest(peer, pairIdentity(), "Guest");
    peer.reliable.push_back(encode(Message{Welcome{.identity = pairIdentity(),
                                                   .accepted = false,
                                                   .assignedPlayer = GuestPlayerId,
                                                   .reason = RejectReason::RoomFull,
                                                   .sessionId = 0,
                                                   .hostName = {},
                                                   .seatKey = 0}}));
    peer.reliable.push_back(encode(Message{Leave{LeaveReason::SessionEnded}}));
    peer.peerState = net::PeerState::Failed;
    guest.poll(net::Millis{1});
    CHECK(guest.phase() == LinkPhase::Rejected);
    CHECK(guest.failure() == LinkFailure::RoomFull);
  }
}

namespace {

struct StallOutcome {
  LinkPhase waited = LinkPhase::Connecting;
  LinkFailure why = LinkFailure::None;
  LinkPhase after = LinkPhase::Connecting;
};

// One step of a lossy network: the sides poll, except the stalled one.
void stepSides(net::LoopbackNetwork& network, const std::array<CoopLink*, 2>& sides,
               std::optional<std::size_t> stalled) {
  network.advance(net::Millis{50});
  for (std::size_t side = 0; side < sides.size(); ++side) {
    if (side != stalled) {
      sides.at(side)->poll(network.now());
    }
  }
}

// `stalled`: which side stops polling (0 the host, 1 the guest); `stall`: for how long.
StallOutcome stallOneSide(std::size_t stalled, net::Millis stall) {
  net::LoopbackNetwork network({.latency = net::Millis{20},
                                .jitter = net::Millis{10},
                                .lossPercent = 5,
                                .duplicatePercent = 0});
  CoopLink host = CoopLink::host(network.link(0), pairIdentity());
  CoopLink guest = CoopLink::guest(network.link(1), pairIdentity(), "Guest");
  const std::array<CoopLink*, 2> sides{&host, &guest};
  for (int step = 0; step < 40; ++step) {
    stepSides(network, sides, std::nullopt);
  }
  REQUIRE(host.phase() == LinkPhase::Ready);
  REQUIRE(guest.phase() == LinkPhase::Ready);
  // The stalled side's game is busy (it neither polls nor sends); the other goes on.
  CoopLink& other = *sides.at(1 - stalled);
  const net::Millis until = network.now() + stall;
  while (network.now() < until && other.phase() == LinkPhase::Ready) {
    stepSides(network, sides, stalled);
  }
  const StallOutcome outcome{.waited = other.phase(), .why = other.failure()};
  for (int step = 0; step < 40; ++step) {
    stepSides(network, sides, std::nullopt);
  }
  return {.waited = outcome.waited, .why = outcome.why, .after = sides.at(stalled)->phase()};
}

} // namespace

TEST_CASE("a side busy with a long load keeps its link, and one that hangs is dropped in time") {
  for (const std::size_t stalled : {std::size_t{0}, std::size_t{1}}) {
    CAPTURE(stalled);
    // A 30 s load: both sides still hold the link once it ends.
    const StallOutcome load = stallOneSide(stalled, net::Millis{30000});
    CHECK(load.waited == LinkPhase::Ready);
    CHECK(load.after == LinkPhase::Ready);
    // A game that hangs: past LinkTimeouts::busy and the silence, the other side lets it go.
    const StallOutcome hung = stallOneSide(stalled, net::Millis{120000});
    CHECK(hung.waited == LinkPhase::Failed);
    CHECK(hung.why == LinkFailure::Silence);
  }
}

TEST_CASE("remote command buffer rejects old sequences and expires to neutral") {
  RemoteCommandBuffer buffer;
  CHECK(buffer.push(
      Commands{.sequence = 0xFFFFFFFFu, .field = {.stickY = 50, .moveTarget = std::nullopt}},
      net::Millis{100}));
  CHECK_FALSE(buffer.push(Commands{.sequence = 0xFFFFFFFEu, .field = {}}, net::Millis{110}));
  CHECK(buffer.push(Commands{.sequence = 0u, .field = {.stickX = -100, .moveTarget = std::nullopt}},
                    net::Millis{120}));
  CHECK(buffer.current(net::Millis{300}).stickX == -100);
  CHECK(buffer.current(net::Millis{371}) == FieldCommand{});
}

TEST_CASE("each side of a cooperative link knows the other's name") {
  CoopPair pair{CoopPairDesc{.hostName = "Mika", .guestName = "Ana"}};
  pair.pump();
  REQUIRE(pair.guest().phase() == LinkPhase::Ready);
  CHECK(pair.host().remoteName() == "Ana");
  CHECK(pair.guest().remoteName() == "Mika");
}

TEST_CASE("the host's admission seats a returning guest by its key and refuses a closed game") {
  std::vector<Hello> heard;
  const auto decide = [&](const Hello& hello) {
    heard.push_back(hello);
    if (hello.rejoinKey == 77) {
      return Admission{.refused = RejectReason::None, .id = 3, .seatKey = 77};
    }
    return Admission{.refused = RejectReason::Closed, .id = GuestPlayerId, .seatKey = 0};
  };
  // Back with its key: the welcome gives it its own seat and the same key again.
  net::LoopbackNetwork back({});
  CoopLink host = CoopLink::host(back.link(0), pairIdentity(), "Mika");
  host.admit(decide);
  CoopLink returning =
      CoopLink::guest(back.link(1), pairIdentity(), "Ana", LinkTimeouts{}, std::uint64_t{77});
  pollHandshake(back, host, returning);
  REQUIRE(returning.phase() == LinkPhase::Ready);
  CHECK(returning.localPlayer() == 3);
  CHECK(returning.seatKey() == 77);
  CHECK(host.guestId() == 3);
  CHECK(host.seatKey() == 77);
  REQUIRE(heard.size() == 1);
  CHECK(heard.front().rejoinKey == 77);
  // A new player while the game is closed to them is turned away with why.
  net::LoopbackNetwork closed({});
  CoopLink closedHost = CoopLink::host(closed.link(0), pairIdentity(), "Mika");
  closedHost.admit(decide);
  CoopLink stranger = CoopLink::guest(closed.link(1), pairIdentity(), "Leo");
  pollHandshake(closed, closedHost, stranger);
  CHECK(stranger.phase() == LinkPhase::Rejected);
  CHECK(stranger.failure() == LinkFailure::RoomClosed);
  CHECK(closedHost.phase() == LinkPhase::Rejected);
}

TEST_CASE_FIXTURE(ReadyPair, "a name told after the hello renames the other side only") {
  REQUIRE(guest().send(Message{PlayerName{.player = GuestPlayerId, .name = "Ana"}}));
  REQUIRE(host().send(Message{PlayerName{.player = HostPlayerId, .name = "Mika"}}));
  pump(5, net::Millis{10});
  CHECK(host().remoteName() == "Ana");
  CHECK(guest().remoteName() == "Mika");
  CHECK_FALSE(host().receive());
  CHECK_FALSE(guest().receive());
  // A guest hears no other player's name from the host through its link: the roster says those.
  REQUIRE(host().send(Message{PlayerName{.player = 2, .name = "Leo"}}));
  pump(5, net::Millis{10});
  CHECK(guest().remoteName() == "Mika");
}
