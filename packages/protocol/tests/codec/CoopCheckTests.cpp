#include <CoopProtocol.hpp>
#include <dwe/net/wire.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace dwe::game::coop;
namespace net = dwe::net;

namespace {

Identity identity(std::uint32_t version = ProtocolVersion) {
  return {.protocol = version, .gameVersion = "1.2.3", .contentHash = "content-hash"};
}

template <typename T>
void roundTrip(const T& value) {
  const auto bytes = encode(Message{value});
  const auto decoded = decode(bytes);
  REQUIRE(decoded);
  REQUIRE(decoded->has_value());
  CHECK(std::get<T>(**decoded) == value);
}

LobbySeat seat(PlayerId id, std::string name = "x", SeatState state = SeatState::Connected) {
  return {.id = id, .name = std::move(name), .state = state};
}

SyncHeld held(PlayerId id, std::string mapId = "m", std::int32_t x = 0) {
  return {.id = id, .mapId = std::move(mapId), .x = x, .y = 0, .z = 0};
}

SyncReport report(std::uint32_t sequence, std::vector<SyncHeld> players = {}) {
  return {.sequence = sequence,
          .snapshotTick = 0,
          .snapshotsLost = 0,
          .snapshotsLate = 0,
          .players = std::move(players)};
}

} // namespace

TEST_CASE("the lobby of up to four seats and the sync diagnostics round-trip and are checked") {
  roundTrip(Lobby{.capacity = 4,
                  .seats = {seat(HostPlayerId, "Mika", SeatState::Ready), seat(1, "Ana"),
                            seat(3, "Leo", SeatState::Ready)},
                  .playing = false,
                  .open = true});
  // A game under way that takes no new players, and the welcome's seat key (#356).
  roundTrip(Lobby{.capacity = 4,
                  .seats = {seat(HostPlayerId, "Mika"), seat(2, "Ana")},
                  .playing = true,
                  .open = false});
  roundTrip(Lobby{.capacity = 3,
                  .seats = {seat(HostPlayerId, "Mika")},
                  .playing = false,
                  .open = true,
                  .difficulty = CoopDifficulty::Hard});
  roundTrip(Lobby{.capacity = 2,
                  .seats = {seat(HostPlayerId, "Mika")},
                  .playing = false,
                  .open = true,
                  .difficulty = CoopDifficulty::Off});
  {
    auto bytes = encode(Message{Lobby{.capacity = 2,
                                      .seats = {seat(HostPlayerId, "Mika")},
                                      .playing = false,
                                      .open = true,
                                      .difficulty = CoopDifficulty::Hard}});
    bytes.pop_back();
    bytes.pop_back();
    const auto older = decode(bytes);
    REQUIRE(older);
    REQUIRE(older->has_value());
    CHECK(std::get<Lobby>(**older).difficulty == CoopDifficulty::Standard);
    CHECK(std::get<Lobby>(**older).roam == CoopRoam::Together);
    bytes.push_back(3);
    CHECK_FALSE(decode(bytes));
  }
  roundTrip(Lobby{.capacity = 4,
                  .seats = {seat(HostPlayerId, "Mika")},
                  .playing = true,
                  .open = true,
                  .difficulty = CoopDifficulty::Standard,
                  .roam = CoopRoam::Free});
  {
    auto bytes = encode(Message{Lobby{.capacity = 2,
                                      .seats = {seat(HostPlayerId, "Mika")},
                                      .playing = false,
                                      .open = true,
                                      .difficulty = CoopDifficulty::Hard,
                                      .roam = CoopRoam::Free}});
    bytes.back() = 2;
    CHECK_FALSE(decode(bytes));
  }
  roundTrip(Welcome{.identity = identity(),
                    .accepted = true,
                    .assignedPlayer = 2,
                    .reason = RejectReason::None,
                    .sessionId = 3,
                    .hostName = {},
                    .seatKey = 0x0123456789ABCDEFULL});
  roundTrip(Welcome{.identity = identity(),
                    .accepted = false,
                    .assignedPlayer = GuestPlayerId,
                    .reason = RejectReason::Closed,
                    .sessionId = 0,
                    .hostName = {},
                    .seatKey = 0});
  roundTrip(SyncWatch{.on = true});
  roundTrip(SyncReport{.sequence = 7,
                       .snapshotTick = 0xFFFFFFF0U,
                       .snapshotsLost = 2,
                       .snapshotsLate = 1,
                       .players = {{.id = 0, .mapId = "mayo01", .x = -10, .y = 0, .z = 30},
                                   {.id = 2, .mapId = "mayo02", .x = 1, .y = 2, .z = 3}}});
  roundTrip(report(0));
  // A lobby always has its host, no more seats than it seats, and no seat twice.
  CHECK_FALSE(decode(
      encode(Message{Lobby{.capacity = 4, .seats = {seat(1)}, .playing = false, .open = true}})));
  CHECK_FALSE(decode(encode(Message{Lobby{
      .capacity = 2, .seats = {seat(0), seat(1), seat(2)}, .playing = false, .open = true}})));
  CHECK_FALSE(decode(
      encode(Message{Lobby{.capacity = 5, .seats = {seat(0)}, .playing = false, .open = true}})));
  CHECK_FALSE(decode(encode(
      Message{Lobby{.capacity = 3, .seats = {seat(0), seat(0)}, .playing = false, .open = true}})));
  CHECK_FALSE(decode(encode(Message{report(1, {held(MaxPlayers)})})));
  CHECK_FALSE(decode(encode(Message{report(1, {held(1, "m", MaxWorldCoordinate + 1)})})));
}

TEST_CASE("cooperative decoder ignores foreign message kinds and rejects damaged frames") {
  CHECK(decode(std::vector<std::uint8_t>{})->has_value() == false);
  CHECK(decode(std::vector<std::uint8_t>{0x10, 0x01})->has_value() == false);
  CHECK_FALSE(decode(std::vector<std::uint8_t>{0xE0, 0x01})->has_value());
  // A kind of the co-op ranges this game does not know is skipped too.
  CHECK_FALSE(decode(std::vector<std::uint8_t>{0x8F, 0x01})->has_value());
  // A known kind cut short is damaged, not foreign.
  CHECK_FALSE(decode(std::vector<std::uint8_t>{PlayerStateKind, 0x01}));

  const auto bytes =
      encode(Message{Commands{.sequence = 5, .field = {.run = true, .moveTarget = std::nullopt}}});
  std::vector<std::uint8_t> truncated = bytes;
  truncated.pop_back();
  CHECK_FALSE(decode(truncated));

  std::vector<std::uint8_t> trailing = bytes;
  trailing.push_back(0xFF);
  CHECK_FALSE(decode(trailing));

  std::vector<std::uint8_t> badFlag = bytes;
  badFlag.at(9) = 2;
  CHECK_FALSE(decode(badFlag));
}

TEST_CASE("cooperative decoder checks identity, snapshots, and view bounds") {
  auto mismatch = encode(Message{
      Hello{.identity = {.protocol = 99, .gameVersion = "1.2.3", .contentHash = "content-hash"},
            .playerName = "Guest",
            .rejoinKey = 0}});
  const auto hello = decode(mismatch);
  REQUIRE(hello);
  CHECK(std::get<Hello>(**hello).identity.protocol == 99);

  Snapshot duplicate{.mapId = "city/field", .entities = {{.networkId = 7}, {.networkId = 7}}};
  CHECK_FALSE(decode(encode(Message{duplicate})));

  Snapshot tooMany{.mapId = "city/field", .entities = {}};
  tooMany.entities.resize(MaxSnapshotEntities + 1);
  CHECK_FALSE(decode(encode(Message{tooMany})));

  const auto badView = encode(Message{ViewState{.player = GuestPlayerId,
                                                .mapId = "city/field",
                                                .left = 100,
                                                .top = 0,
                                                .right = 100,
                                                .bottom = 100}});
  CHECK_FALSE(decode(badView));

  ProfileChunk badChunk{.transferId = 1, .index = 1, .count = 1, .bytes = {0x01}};
  CHECK_FALSE(decode(encode(Message{badChunk})));

  Snapshot atDatagramLimit{.mapId = std::string(255, 'm'), .entities = {}};
  for (std::size_t i = 0; i < MaxSnapshotEntities; ++i) {
    atDatagramLimit.entities.push_back(EntityState{.networkId = static_cast<std::uint16_t>(i)});
  }
  const net::Bytes maximumSnapshot = encode(Message{atDatagramLimit});
  CHECK(maximumSnapshot.size() + 1 <= net::MaxDatagram);
  CHECK(decode(maximumSnapshot));

  JoinState maximumJoin{.mapId = "field", .saveTransferId = 1, .saveChunkCount = 1, .entities = {}};
  for (std::size_t i = 0; i < MaxJoinEntities; ++i) {
    maximumJoin.entities.push_back(EntityState{.networkId = static_cast<std::uint16_t>(i)});
  }
  CHECK(decode(encode(Message{maximumJoin})));
}

TEST_CASE("an accepted welcome tells the guest the host's name; a rejected one reads as before") {
  roundTrip(Welcome{.identity = identity(),
                    .accepted = true,
                    .assignedPlayer = GuestPlayerId,
                    .reason = RejectReason::None,
                    .sessionId = 7,
                    .hostName = "José",
                    .seatKey = 0});
  // A rejected welcome has no name: the same bytes as the first protocol's, which an older guest
  // reads to say why it was turned away.
  const Welcome rejected{.identity = identity(),
                         .accepted = false,
                         .assignedPlayer = GuestPlayerId,
                         .reason = RejectReason::VersionMismatch,
                         .sessionId = 0,
                         .hostName = "Mika",
                         .seatKey = 0};
  const auto bytes = encode(Message{rejected});
  const auto plain = encode(Message{Welcome{.identity = identity(),
                                            .accepted = false,
                                            .assignedPlayer = GuestPlayerId,
                                            .reason = RejectReason::VersionMismatch,
                                            .sessionId = 0,
                                            .hostName = {},
                                            .seatKey = 0}});
  CHECK(bytes == plain);
  // An older host's accepted welcome (no name) still reads, with no name.
  const auto older = decode(encode(Message{Welcome{.identity = identity(),
                                                   .accepted = true,
                                                   .assignedPlayer = GuestPlayerId,
                                                   .reason = RejectReason::None,
                                                   .sessionId = 9,
                                                   .hostName = {},
                                                   .seatKey = 0}}));
  REQUIRE(older);
  REQUIRE(older->has_value());
  CHECK(std::get<Welcome>(**older).hostName.empty());
}

TEST_CASE("every message has its own kind byte, which decodes back to the same message") {
  std::array<bool, 256> taken{};
  [&]<std::size_t... Index>(std::index_sequence<Index...>) {
    (
        [&] {
          CAPTURE(Index);
          const net::Bytes bytes = encode(Message{std::in_place_index<Index>});
          REQUIRE_FALSE(bytes.empty());
          CHECK_FALSE(taken.at(bytes.front()));
          taken.at(bytes.front()) = true;
          const auto decoded = decode(bytes);
          if (decoded && decoded->has_value()) {
            CHECK((*decoded)->index() == Index);
          }
        }(),
        ...);
  }(std::make_index_sequence<std::variant_size_v<Message>>{});
}
