#include <CoopProtocol.hpp>
#include <NetWire.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "CoopCodecChecks.hpp"

using namespace dwe::game::coop;
using namespace dwe::game::coop::checks;
namespace net = dwe::net;

TEST_CASE("cooperative handshake, profile and leave messages round trip") {
  roundTrip(Hello{.identity = sampleIdentity(), .playerName = "Guest", .rejoinKey = 0});
  roundTrip(Hello{
      .identity = sampleIdentity(), .playerName = "Guest", .rejoinKey = 0xABCDEF0123456789ULL});
  roundTrip(Welcome{.identity = sampleIdentity(),
                    .accepted = true,
                    .assignedPlayer = GuestPlayerId,
                    .reason = RejectReason::None,
                    .sessionId = 0x1020304050607080ULL,
                    .hostName = {},
                    .seatKey = 0});
  roundTrip(Welcome{.identity = sampleIdentity(),
                    .accepted = false,
                    .assignedPlayer = GuestPlayerId,
                    .reason = RejectReason::RoomFull,
                    .sessionId = 42,
                    .hostName = {},
                    .seatKey = 0});
  roundTrip(Ready{.ready = false});
  roundTrip(Ready{.ready = true});
  roundTrip(JoinState{.formatVersion = 1,
                      .mapId = "city/field",
                      .worldTick = 321,
                      .saveTransferId = 99,
                      .saveChunkCount = 4,
                      .entities = {{.networkId = 4,
                                    .owner = GuestPlayerId,
                                    .role = EntityRole::Partner,
                                    .x = 42,
                                    .y = 0,
                                    .z = -80,
                                    .yaw = 60000,
                                    .motion = Motion::Idle}}});
  roundTrip(Commands{.sequence = 0xF0E0D0C0U,
                     .field = {.stickX = -32767,
                               .stickY = 32767,
                               .run = true,
                               .cancelTarget = false,
                               .confirm = true,
                               .moveTarget = WorldPoint{.x = -123456, .z = 789012}}});
  roundTrip(Commands{.sequence = 12, .field = {}});
  roundTrip(Snapshot{.mapId = "m", .worldTick = 1, .entities = {}, .npcsWhole = true});
  roundTrip(Snapshot{.mapId = "city/field",
                     .worldTick = 456,
                     .acknowledgedCommand = 78,
                     .entities = {{.networkId = 1,
                                   .owner = HostPlayerId,
                                   .role = EntityRole::Player,
                                   .x = -1000,
                                   .y = 3,
                                   .z = 2000,
                                   .yaw = 65530,
                                   .motion = Motion::Run,
                                   .action = ActionClip{.clip = 7, .starts = 2},
                                   .teleports = TeleportWrap - 1},
                                  {.networkId = 2,
                                   .owner = GuestPlayerId,
                                   .role = EntityRole::Partner,
                                   .x = 1000,
                                   .y = 0,
                                   .z = -2000,
                                   .yaw = 19,
                                   .motion = Motion::Walk}}});
  roundTrip(ViewState{.player = GuestPlayerId,
                      .sequence = 80,
                      .mapId = "city/field",
                      .left = 100,
                      .top = 200,
                      .right = 1380,
                      .bottom = 920});
  roundTrip(ProfileChunk{.transferId = 88, .index = 0, .count = 1, .bytes = {1, 2, 3, 4}});
  roundTrip(ProfileChunk{.transferId = 89,
                         .index = 0,
                         .count = 1,
                         .kind = ProfilePayloadKind::HostSave,
                         .bytes = {5, 6, 7}});
  roundTrip(Leave{.reason = LeaveReason::Disconnected});
}

TEST_CASE("player states, rosters and positions round trip and are checked") {
  roundTrip(PlayerState{.player = 3,
                        .sequence = 0xFFFFFFFEU,
                        .epoch = 9,
                        .mapId = "mayo01",
                        .x = -2309,
                        .y = 0,
                        .z = MaxWorldCoordinate,
                        .yaw = 65535,
                        .motion = Motion::Walk,
                        .teleports = 5});
  roundTrip(PlayerState{.player = 2, .sequence = 7, .epoch = 1, .mapId = "start", .away = true});
  roundTrip(PlayerCorrection{.player = 2,
                             .epoch = 4,
                             .mapId = "mayo02",
                             .exit = 1,
                             .x = 10,
                             .y = -5,
                             .z = 20,
                             .yaw = 300});
  roundTrip(PlayerCorrection{
      .player = 1, .epoch = 1, .mapId = "m", .exit = {}, .x = 0, .y = 0, .z = 0, .yaw = 0});
  // Only guests send states and get corrections; a roster always has its host.
  CHECK_FALSE(decode(encode(Message{PlayerState{.player = HostPlayerId, .mapId = "m"}})));
  CHECK_FALSE(decode(encode(Message{PlayerState{.player = MaxPlayers, .mapId = "m"}})));
  CHECK_FALSE(decode(encode(Message{Roster{
      .revision = 1, .players = {{.id = 1, .name = "g", .partnerSpecies = {}, .mapId = {}}}}})));
  // Where each player stands (#450).
  roundTrip(Roster{
      .revision = 3,
      .players = {
          {.id = HostPlayerId, .name = "h", .partnerSpecies = "agu", .mapId = "mayo02"},
          {.id = 2, .name = "g", .partnerSpecies = {}, .mapId = "drim01", .fighting = true}}});
  CHECK_FALSE(decode(
      encode(Message{Roster{.revision = 1,
                            .players = {{.id = HostPlayerId,
                                         .name = "h",
                                         .partnerSpecies = {},
                                         .mapId = std::string(MaxEventMapText + 1, 'm')}}}})));
}

TEST_CASE("free roam's relay of a host-less map's players round trips") {
  // Free roam's relay of a host-less map's players and a map's live edits (#450).
  roundTrip(PlayerState{
      .player = 2, .sequence = 9, .epoch = 1, .mapId = "drim01", .away = false, .fighting = true});
  const PlayerState walker{.player = 2,
                           .sequence = 30,
                           .epoch = 2,
                           .mapId = "drim01",
                           .x = 100,
                           .y = 0,
                           .z = -40,
                           .yaw = 900,
                           .motion = Motion::Run,
                           .action = ActionClip{.clip = 0x21, .starts = 3},
                           .partner = HeldPartner{.x = 150, .y = 0, .z = -40, .yaw = 900}};
  PlayerState other = walker;
  other.player = 3;
  roundTrip(MapPlayers{.mapId = "drim01", .players = {walker, other}});
  roundTrip(MapPlayers{.mapId = "drim01", .players = {}});
  CHECK_FALSE(decode(encode(Message{MapPlayers{.mapId = "drim01", .players = {walker, walker}}})));
  other.riding = -1234567;
  roundTrip(MapPlayers{.mapId = "drim01", .players = {walker, other}});
  CHECK_FALSE(decode(encode(Message{MapPlayers{.mapId = {}, .players = {}}})));
  roundTrip(MapEdits{
      .mapId = "drim01",
      .edits = {{.kind = WorldEditKind::MapObject, .key = 3, .value = 1},
                {.kind = WorldEditKind::MapBlock, .key = 4, .value = 5, .width = 2, .height = 1}}});
  CHECK_FALSE(decode(encode(Message{MapEdits{.mapId = {}, .edits = {}}})));
  // A host-less map's lead (#450, protocol 18).
  roundTrip(Roster{.revision = 4,
                   .players = {{.id = 0, .name = "h", .partnerSpecies = {}, .mapId = "room08"},
                               {.id = 2,
                                .name = "g",
                                .partnerSpecies = {},
                                .mapId = "gias01",
                                .fighting = false,
                                .lead = true}}});
}

TEST_CASE("a map's lead sends its creatures, gone slots, taken items and battles") {
  const EntityState wild{.networkId = NpcNetworkBase + 3,
                         .owner = 2,
                         .role = EntityRole::Npc,
                         .x = 300,
                         .y = 0,
                         .z = -900,
                         .yaw = 1024,
                         .motion = Motion::Walk};
  roundTrip(LeadNpcs{.mapId = "gias01", .lead = 2, .tick = 77, .npcs = {wild}, .npcsWhole = true});
  roundTrip(LeadNpcs{.mapId = "gias01", .lead = 2, .tick = 78, .npcs = {}, .npcsWhole = true});
  CHECK_FALSE(decode(encode(Message{LeadNpcs{.mapId = "gias01", .lead = 0, .npcs = {}}})));
  CHECK_FALSE(
      decode(encode(Message{LeadNpcs{.mapId = "gias01", .lead = 2, .npcs = {wild, wild}}})));
  EntityState player = wild;
  player.role = EntityRole::Player;
  CHECK_FALSE(decode(encode(Message{LeadNpcs{.mapId = "gias01", .lead = 2, .npcs = {player}}})));
  roundTrip(NpcsGone{.mapId = "gias01", .slots = {3, 5}});
  CHECK_FALSE(decode(encode(Message{NpcsGone{.mapId = "gias01", .slots = {}}})));
  CHECK_FALSE(decode(encode(Message{NpcsGone{.mapId = "gias01", .slots = {3, 3}}})));
  CHECK_FALSE(decode(encode(Message{NpcsGone{.mapId = "gias01", .slots = {-1}}})));
  roundTrip(GroundTaken{.mapId = "gias01", .slot = 4, .id = 12});
  CHECK_FALSE(decode(encode(Message{GroundTaken{.mapId = "gias01", .slot = 4, .id = 0}})));
  roundTrip(LeadBattle{.peer = 2,
                       .message = BattleBegin{.battle = 3,
                                              .starter = HostPlayerId,
                                              .mapId = "gias01",
                                              .enemyNpcs = {4},
                                              .species = {"Agumon", "Kunemon", "Gabumon"},
                                              .allies = {2}}});
  roundTrip(LeadBattle{
      .peer = 3,
      .message = BattleAction{
          .battle = 3, .kind = BattleActionKind::ThrowItem, .value = 1, .item = "Meat"}});
  roundTrip(
      LeadBattle{.peer = 1,
                 .message = BattleFrame{.battle = 3,
                                        .frame = 9,
                                        .menu = {1, 2, 8},
                                        .fighters = {{.hp = 400, .maxHp = 400}},
                                        .figures = {{.slot = PartnerFigureSlot}},
                                        .throws = {{.serial = 1, .thrower = 2, .item = "Meat"}}}});
  CHECK_FALSE(decode(encode(Message{LeadBattle{.peer = 0, .message = BattleAction{}}})));
  // Only a battle message goes in the envelope, whole.
  net::Bytes wrapped{LeadBattleKind, 2};
  const net::Bytes taken = encode(Message{GroundTaken{.mapId = "gias01", .slot = 4, .id = 12}});
  wrapped.insert(wrapped.end(), taken.begin(), taken.end());
  CHECK_FALSE(decode(wrapped));
  net::Bytes cut = encode(Message{LeadBattle{
      .peer = 2,
      .message = BattleAction{
          .battle = 3, .kind = BattleActionKind::ThrowItem, .value = 1, .item = "Meat"}}});
  cut.pop_back();
  CHECK_FALSE(decode(cut));
}

TEST_CASE("a travel ask names a player of the session") {
  // «Go to» names a player of the session, the host included.
  roundTrip(TravelAsk{.to = HostPlayerId});
  roundTrip(TravelAsk{.to = 3});
  CHECK_FALSE(decode(encode(Message{TravelAsk{.to = 7}})));
}

TEST_CASE("the riders of a map round trip in its snapshots, each player once") {
  const FigureSeat seat{.player = 2, .figure = -1234567};
  roundTrip(Snapshot{
      .mapId = "drim01", .worldTick = 9, .riders = {{.player = HostPlayerId, .figure = 5}, seat}});
  CHECK_FALSE(decode(encode(Message{Snapshot{.mapId = "drim01", .riders = {seat, seat}}})));
}

TEST_CASE("the figures' edits of a map round trip, with whatever comes after them") {
  roundTrip(MapEdits{
      .mapId = "drim01",
      .edits = {{.kind = WorldEditKind::MapFigure, .key = -1234567, .value = -7654321},
                {.kind = WorldEditKind::MapBlock, .key = 4, .value = 5, .width = 2, .height = 1},
                {.kind = WorldEditKind::MapFiguresHome, .key = 0, .value = 0},
                {.kind = WorldEditKind::MapObject, .key = 3, .value = 1}}});
  roundTrip(WorldAsk{.ask = 8,
                     .mapId = "drim01",
                     .edits = {{.kind = WorldEditKind::MapFiguresAsk, .key = -1234567}}});
}
