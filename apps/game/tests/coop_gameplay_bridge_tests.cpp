#include <Field.hpp>
#include <NetLoopback.hpp>
#include <SceneWorld.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <optional>
#include <variant>

#include "coop/bridge/CoopGameplayBridge.hpp"
#include "coop/snapshot/CoopSnapshot.hpp"
#include "packages/game/field/tests/fixture.hpp"

using namespace dwe::app;

namespace {
dwe::game::coop::Identity testIdentity() {
  return {.protocol = dwe::game::coop::ProtocolVersion,
          .gameVersion = "test",
          .contentHash = "content"};
}

// The partner of `owner` among the presented world's entities.
std::optional<PresentedCoopEntity> partnerOf(const PresentedCoopWorld& world,
                                             dwe::game::coop::PlayerId owner) {
  const auto found = std::ranges::find_if(world.entities, [&](const auto& entity) {
    return entity.owner == owner && entity.role == dwe::game::coop::EntityRole::Partner;
  });
  return found == world.entities.end() ? std::nullopt : std::optional{*found};
}
} // namespace

TEST_CASE("coop gameplay bridge routes guest movement into the host controller") {
  using namespace dwe::game::coop;
  dwe::net::LoopbackNetwork network({});
  CoopLink hostLink = CoopLink::host(network.link(0), testIdentity());
  CoopLink guestLink = CoopLink::guest(network.link(1), testIdentity(), "Guest");
  NetworkFieldController remoteController;
  CoopGameplayBridge host{hostLink, remoteController};
  NetworkFieldController unusedController;
  CoopGameplayBridge guest{guestLink, unusedController};

  for (int i = 0; i < 8; ++i) {
    network.advance(dwe::net::Millis{1});
    host.poll(network.now());
    guest.poll(network.now());
  }
  REQUIRE(hostLink.phase() == LinkPhase::Ready);
  REQUIRE(guestLink.phase() == LinkPhase::Ready);

  PlayerCommands local;
  local.sequence = 23;
  local.field.stick = {0.25F, -1.0F};
  local.field.run = true;
  local.field.moveTarget = glm::vec3{120.0F, 0.0F, -45.0F};
  REQUIRE(guest.sendLocalField(local));

  network.advance(dwe::net::Millis{1});
  host.poll(network.now());
  const PlayerCommands received = remoteController.next(0);
  CHECK(received.sequence == 23);
  CHECK(received.field.stick.x == doctest::Approx(0.25F).epsilon(0.0001));
  CHECK(received.field.stick.y == -1.0F);
  CHECK(received.field.run);
  REQUIRE(received.field.moveTarget);
  CHECK(received.field.moveTarget->x == 120.0F);
  CHECK(received.field.moveTarget->z == -45.0F);

  const Snapshot snapshot{
      .mapId = "field/main",
      .worldTick = 90,
      .acknowledgedCommand = 23,
      .entities = {{.networkId = 1, .owner = HostPlayerId, .role = EntityRole::Player, .x = 10},
                   {.networkId = 3, .owner = GuestPlayerId, .role = EntityRole::Player, .x = 120}}};
  CHECK_FALSE(guest.sendHostSnapshot(snapshot));
  REQUIRE(host.sendHostSnapshot(snapshot));
  network.advance(dwe::net::Millis{1});
  guest.poll(network.now());
  const auto receivedSnapshot = guest.hostView().presentedWorld(network.now());
  REQUIRE(receivedSnapshot);
  CHECK(receivedSnapshot->mapId == snapshot.mapId);
  REQUIRE(receivedSnapshot->entities.size() == 2);
  CHECK(receivedSnapshot->entities[1].networkId == 3);
  CHECK(receivedSnapshot->entities[1].position.x == doctest::Approx(120.0F));
}

TEST_CASE("the guest's partner offer reaches the host's battles") {
  using namespace dwe::game::coop;
  dwe::net::LoopbackNetwork network({});
  CoopLink hostLink = CoopLink::host(network.link(0), testIdentity());
  CoopLink guestLink = CoopLink::guest(network.link(1), testIdentity(), "Guest");
  NetworkFieldController remoteController;
  CoopGameplayBridge host{hostLink, remoteController};
  NetworkFieldController unusedController;
  CoopGameplayBridge guest{guestLink, unusedController};
  for (int i = 0; i < 8; ++i) {
    network.advance(dwe::net::Millis{1});
    host.poll(network.now());
    guest.poll(network.now());
  }
  REQUIRE(guestLink.phase() == LinkPhase::Ready);

  BattleFighterProfile fighter;
  fighter.species = "gabu";
  fighter.hp = 700;
  REQUIRE(guest.sendBattle(Message{BattleOffer{.available = true, .fighter = fighter}}));
  std::optional<Message> received;
  for (int i = 0; i < 8 && !received; ++i) {
    network.advance(dwe::net::Millis{1});
    guest.poll(network.now());
    host.poll(network.now());
    received = host.receiveBattle();
  }
  REQUIRE(received);
  const auto* offer = std::get_if<BattleOffer>(&*received);
  REQUIRE(offer != nullptr);
  CHECK(offer->available);
  CHECK(offer->fighter.species == "gabu");
}

TEST_CASE("a bridge drops what no part of the play reads instead of queueing it") {
  // A guest in play that keeps sending lobby messages (its ready, its save's chunks) must not grow
  // a queue on the host that nothing drains; the messages the play reads still get through.
  using namespace dwe::game::coop;
  dwe::net::LoopbackNetwork network({});
  CoopLink hostLink = CoopLink::host(network.link(0), testIdentity());
  CoopLink guestLink = CoopLink::guest(network.link(1), testIdentity(), "Guest");
  NetworkFieldController hostController;
  NetworkFieldController guestController;
  CoopGameplayBridge host{hostLink, hostController};
  CoopGameplayBridge guest{guestLink, guestController};
  for (int i = 0; i < 8; ++i) {
    network.advance(dwe::net::Millis{1});
    host.poll(network.now());
    guest.poll(network.now());
  }
  REQUIRE(hostLink.phase() == LinkPhase::Ready);

  constexpr std::size_t Flood = 200;
  for (std::size_t i = 0; i < Flood; ++i) {
    REQUIRE(guestLink.send(Message{Ready{.ready = true}}));
    REQUIRE(guestLink.send(Message{ProfileChunk{.transferId = static_cast<std::uint32_t>(i + 1),
                                                .index = 0,
                                                .count = 1,
                                                .kind = ProfilePayloadKind::GuestSave,
                                                .bytes = dwe::net::Bytes(64, 7)}}));
  }
  PlayerCommands walk;
  walk.sequence = 5;
  walk.field.stick = {1.0F, 0.0F};
  REQUIRE(guest.sendLocalField(walk));
  for (int i = 0; i < 20; ++i) {
    network.advance(dwe::net::Millis{1});
    host.poll(network.now());
    guest.poll(network.now());
  }
  CHECK(host.ignored() == Flood * 2);
  CHECK_FALSE(host.receiveBattle());
  CHECK_FALSE(host.receive(dwe::game::coop::MessageFeature::Trades));
  CHECK(host.drain(dwe::game::coop::MessageFeature::World).empty());
  CHECK(hostController.latestSequence() == 5U);
}

TEST_CASE("each game sees the other player's partner following them, interpolated") {
  // The host's field moves the guest and the guest's partner; its snapshots carry both pairs, so
  // the guest draws the host's partner and the host draws the guest's partner from its own field.
  using namespace dwe::game::coop;
  dwe::net::LoopbackNetwork network({});
  CoopLink hostLink = CoopLink::host(network.link(0), testIdentity());
  CoopLink guestLink = CoopLink::guest(network.link(1), testIdentity(), "Guest");
  NetworkFieldController guestOnHost;
  CoopGameplayBridge host{hostLink, guestOnHost};
  NetworkFieldController unused;
  CoopGameplayBridge guest{guestLink, unused};
  for (int i = 0; i < 8; ++i) {
    network.advance(dwe::net::Millis{1});
    host.poll(network.now());
    guest.poll(network.now());
  }
  REQUIRE(guestLink.phase() == LinkPhase::Ready);

  dwe::scene::World world;
  dwe::game::field::Field field{world, dwe::game::field::testing::originalRules()};
  field.enterMapAt(dwe::game::field::testing::roomMap("room"),
                   {.position = {-1500.0F, 0.0F, 0.0F}, .yaw = 0.0F});
  REQUIRE(field.actors().guests().add(dwe::game::coop::GuestPlayerId,
                                      {.position = {0.0F, 0.0F, 0.0F}, .yaw = 0.0F}));
  REQUIRE(field.actors().guests().addPartner(dwe::game::coop::GuestPlayerId, "models/guest_partner",
                                             120.0F));
  const glm::vec3 startedAt =
      field.actors().guests().partner(dwe::game::coop::GuestPlayerId)->position;
  REQUIRE(field.actors().guests().setInput(dwe::game::coop::GuestPlayerId,
                                           {.stick = {1.0F, 0.0F}, .run = true}));

  std::uint32_t worldTick = 0;
  const auto send = [&] {
    auto snapshot = makeCoopSnapshot(field, field.terrain().mapId(), ++worldTick, 0);
    REQUIRE(snapshot);
    REQUIRE(host.sendHostSnapshot(*snapshot));
    network.advance(dwe::net::Millis{1});
    guest.poll(network.now());
  };
  for (int tick = 0; tick < 60; ++tick) {
    field.tick(1.0F / 60.0F);
  }
  send();
  for (int tick = 0; tick < 3; ++tick) {
    field.tick(1.0F / 60.0F);
  }
  send();

  // The host stamped the snapshots 50 ms apart (world ticks 1 and 2): drawn 100 ms behind the
  // quickest delivery, `received` + 50 shows the first, + 100 the second, + 75 halfway.
  const dwe::net::Millis received = network.now();
  const auto before = guest.hostView().presentedWorld(received + dwe::net::Millis{50});
  const auto middle = guest.hostView().presentedWorld(received + dwe::net::Millis{75});
  const auto after = guest.hostView().presentedWorld(received + dwe::net::Millis{100});
  REQUIRE(before);
  REQUIRE(middle);
  REQUIRE(after);
  CHECK(after->entities.size() == 4);
  const auto hostPartner = partnerOf(*after, dwe::game::coop::HostPlayerId);
  REQUIRE(hostPartner);
  CHECK(hostPartner->networkId == 2);
  const auto guestBefore = partnerOf(*before, dwe::game::coop::GuestPlayerId);
  const auto guestMiddle = partnerOf(*middle, dwe::game::coop::GuestPlayerId);
  const auto guestAfter = partnerOf(*after, dwe::game::coop::GuestPlayerId);
  REQUIRE(guestBefore);
  REQUIRE(guestMiddle);
  REQUIRE(guestAfter);
  CHECK(guestAfter->networkId == 4);
  // It ran after the guest, and between two snapshots it is drawn between them.
  CHECK(guestAfter->position.x > startedAt.x + 300.0F);
  CHECK(guestAfter->motion != dwe::game::coop::Motion::Idle);
  CHECK(guestAfter->position.x > guestBefore->position.x);
  CHECK(guestMiddle->position.x > guestBefore->position.x);
  CHECK(guestMiddle->position.x < guestAfter->position.x);
}

TEST_CASE("a map lead's NPCs reach the host's world queue and a guest's own track (#450)") {
  using namespace dwe::game::coop;
  dwe::net::LoopbackNetwork network({});
  CoopLink hostLink = CoopLink::host(network.link(0), testIdentity());
  CoopLink guestLink = CoopLink::guest(network.link(1), testIdentity(), "Guest");
  NetworkFieldController hostController;
  CoopGameplayBridge host{hostLink, hostController};
  NetworkFieldController guestController;
  CoopGameplayBridge guest{guestLink, guestController};
  for (int i = 0; i < 8; ++i) {
    network.advance(dwe::net::Millis{1});
    host.poll(network.now());
    guest.poll(network.now());
  }
  REQUIRE(guestLink.phase() == LinkPhase::Ready);

  const EntityState wild{.networkId = NpcNetworkBase + 2,
                         .owner = HostPlayerId,
                         .role = EntityRole::Npc,
                         .x = 100,
                         .y = 0,
                         .z = 200,
                         .yaw = 0,
                         .motion = Motion::Walk};
  const LeadNpcs npcs{.mapId = "cave", .lead = 1, .tick = 1, .npcs = {wild}, .npcsWhole = true};
  REQUIRE(guest.send(Message{npcs}));
  network.advance(dwe::net::Millis{1});
  host.poll(network.now());
  const auto onHost = host.drain(dwe::game::coop::MessageFeature::World);
  REQUIRE(onHost.size() == 1);
  CHECK(std::get<LeadNpcs>(onHost.front()) == npcs);
  // «Go to» goes the same way.
  REQUIRE(guest.send(Message{TravelAsk{.to = HostPlayerId}}));
  for (int i = 0; i < 4; ++i) {
    network.advance(dwe::net::Millis{1});
    guest.poll(network.now());
    host.poll(network.now());
  }
  const auto asked = host.drain(dwe::game::coop::MessageFeature::World);
  REQUIRE(asked.size() == 1);
  CHECK(std::holds_alternative<TravelAsk>(asked.front()));

  CHECK_FALSE(guest.hostView().presentedLeadNpcs(network.now()));
  REQUIRE(host.send(Message{npcs}));
  network.advance(dwe::net::Millis{1});
  guest.poll(network.now());
  CHECK(guest.drain(dwe::game::coop::MessageFeature::World).empty());
  const auto shown = guest.hostView().presentedLeadNpcs(network.now());
  REQUIRE(shown);
  CHECK(shown->mapId == "cave");
  CHECK(shown->npcsWhole);
  REQUIRE(shown->entities.size() == 1);
  CHECK(shown->entities.front().networkId == NpcNetworkBase + 2);
  // Without word from the lead its NPCs are no longer shown.
  CHECK_FALSE(guest.hostView().presentedLeadNpcs(network.now() + CoopHostView::LeadQuiet +
                                                 dwe::net::Millis{1}));
}
