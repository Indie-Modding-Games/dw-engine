// What each player's game does to its partner that the others' games must show the same.

#include <Field.hpp>
#include <SceneWorld.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "CoopOutgoingSupport.hpp"
#include "coop/snapshot/CoopSnapshot.hpp"
#include "coop/world/CoopWorld.hpp"
#include "packages/game/coop/tests/support/coop_pair.hpp"
#include "packages/game/field/tests/fixture.hpp"

using namespace dwe::app;
namespace coop = dwe::game::coop;
using dwe::app::test::messagesOf;
using dwe::game::field::Field;
using dwe::game::field::PlayedClip;
using dwe::game::field::testing::originalRules;
using dwe::game::field::testing::roomMap;
using dwe::net::Millis;

namespace {

dwe::assets::SpawnPoint at(float x, float z) {
  return {.position = {x, 0.0F, z}, .yaw = 0.0F};
}

std::string partnerIn(const coop::Roster& roster, coop::PlayerId id) {
  const auto found = std::ranges::find(roster.players, id, &coop::RosterEntry::id);
  return found != roster.players.end() ? found->partnerSpecies : std::string{};
}

struct HostSession {
  dwe::scene::World world;
  Field field{world, originalRules()};
  CoopHostWorld host{"Host", ""};
  coop::PlayerCorrection placed;
  coop::Roster roster;

  HostSession() {
    field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
    REQUIRE(host.join("Guest", "agumon", Millis{0}) == coop::GuestPlayerId);
    REQUIRE(field.actors().guests().add(coop::GuestPlayerId, at(500.0F, 0.0F)));
    REQUIRE(
        field.actors().guests().addPartner(coop::GuestPlayerId, "models/guest_partner", 120.0F));
    const auto out = host.tick(field, 1, std::nullopt, Millis{0});
    const auto corrections = messagesOf<coop::PlayerCorrection>(out, coop::GuestPlayerId);
    REQUIRE(corrections.size() == 1);
    placed = corrections.front();
    const auto rosters = messagesOf<coop::Roster>(out, coop::GuestPlayerId);
    REQUIRE(rosters.size() == 1);
    roster = rosters.front();
  }
};

struct GuestSession {
  dwe::scene::World world;
  Field field{world, originalRules()};
  CoopGuestWorld guest{coop::GuestPlayerId};

  explicit GuestSession(const coop::PlayerCorrection& placed) {
    field.enterMapAt(roomMap("room"), at(0.0F, 0.0F));
    guest.receive(placed);
    if (const auto move = guest.apply(field, false)) {
      field.actors().spacing().placeAt(field.actors().host().entity(), move->at.position,
                                       move->at.yaw);
    }
    REQUIRE_FALSE(guest.apply(field, false));
  }
};

// Where the snapshot the host would send puts the entity of this owner and role.
glm::vec3 snapshotPosition(Field& field, coop::PlayerId owner, coop::EntityRole role) {
  const auto snapshot = makeCoopSnapshot(field, "room", 1, 0, {});
  REQUIRE(snapshot);
  const auto found = std::ranges::find_if(snapshot->entities, [&](const coop::EntityState& e) {
    return e.owner == owner && e.role == role;
  });
  REQUIRE(found != snapshot->entities.end());
  return glm::vec3{static_cast<float>(found->x), 0.0F, static_cast<float>(found->z)};
}

} // namespace

TEST_CASE("co-op evolution: the host's new form reaches every guest's roster once") {
  HostSession session;
  session.host.setPartner(coop::HostPlayerId, "agumon");
  auto rosters = messagesOf<coop::Roster>(
      session.host.tick(session.field, 1, std::nullopt, Millis{16}), coop::GuestPlayerId);
  REQUIRE(rosters.size() == 1);
  CHECK(partnerIn(rosters.front(), coop::HostPlayerId) == "agumon");

  // It evolves: one roster with the new form, and nothing more while it stays so.
  session.host.setPartner(coop::HostPlayerId, "greymon");
  rosters = messagesOf<coop::Roster>(session.host.tick(session.field, 1, std::nullopt, Millis{33}),
                                     coop::GuestPlayerId);
  REQUIRE(rosters.size() == 1);
  CHECK(partnerIn(rosters.front(), coop::HostPlayerId) == "greymon");
  CHECK(partnerIn(rosters.front(), coop::GuestPlayerId) == "agumon");
  session.host.setPartner(coop::HostPlayerId, "greymon");
  CHECK(messagesOf<coop::Roster>(session.host.tick(session.field, 1, std::nullopt, Millis{50}),
                                 coop::GuestPlayerId)
            .empty());

  GuestSession guest{session.placed};
  guest.guest.receive(rosters.front());
  CHECK(guest.guest.session().partnerOf(coop::HostPlayerId) == "greymon");
}

TEST_CASE("co-op evolution: a guest's new form is told to the host until its roster lists it") {
  HostSession session;
  GuestSession guest{session.placed};
  // No roster yet: nothing to compare with.
  CHECK_FALSE(guest.guest.partnerForm("agumon", 1));
  guest.guest.receive(session.roster);
  // The roster already says so.
  CHECK_FALSE(guest.guest.partnerForm("agumon", 2));

  // It evolves on the guest's machine: the form goes once, and again a second later while the
  // host's roster still lists the old one (a form lost before the host's play read the link).
  const auto form = guest.guest.partnerForm("greymon", 3);
  REQUIRE(form);
  CHECK(form->player == coop::GuestPlayerId);
  CHECK(form->species == "greymon");
  CHECK_FALSE(guest.guest.partnerForm("greymon", 30));
  REQUIRE(guest.guest.partnerForm("greymon", 63));

  // The host takes it for the link's player, whatever the message names.
  session.host.receive(coop::GuestPlayerId,
                       coop::PartnerForm{.player = 3, .species = form->species}, Millis{40});
  CHECK(session.host.authority().find(coop::GuestPlayerId)->partnerSpecies == "greymon");
  const auto rosters = messagesOf<coop::Roster>(
      session.host.tick(session.field, 1, std::nullopt, Millis{50}), coop::GuestPlayerId);
  REQUIRE(rosters.size() == 1);
  CHECK(partnerIn(rosters.front(), coop::GuestPlayerId) == "greymon");
  guest.guest.receive(rosters.front());
  CHECK_FALSE(guest.guest.partnerForm("greymon", 200));
}

TEST_CASE("co-op training: a guest's course shows on the host where and as the guest plays it") {
  HostSession session;
  GuestSession guest{session.placed};
  const glm::vec3 equipment{900.0F, 0.0F, 700.0F};
  guest.field.stage().holds().holdForScript(true);
  guest.field.stage().script().place(guest.field.actors().partner().entity(), equipment);
  guest.field.stage().script().animate(guest.field.actors().partner().entity(), 41);
  guest.field.stage().script().animate(guest.field.actors().host().entity(), 5);
  const auto state = guest.guest.report(guest.field, false, 3);
  REQUIRE(state);
  REQUIRE(state->partner);
  CHECK(state->partner->x == 900);
  CHECK(state->partner->z == 700);
  REQUIRE(state->partner->action);
  CHECK(state->partner->action->clip == 41);
  CHECK(state->partner->action->starts == 1);
  REQUIRE(state->action);
  CHECK(state->action->clip == 5);

  // The host's copy of the guest's partner stands there and plays it, instead of following.
  session.host.receive(coop::GuestPlayerId, *state, Millis{50});
  (void)session.host.tick(session.field, 1, std::nullopt, Millis{200});
  session.field.tick(1.0F / 60.0F);
  const auto partner = session.field.actors().guests().partner(coop::GuestPlayerId);
  REQUIRE(partner);
  CHECK(glm::distance(partner->position, equipment) < 1.0F);
  const auto entity = *session.field.actors().guests().partnerEntity(coop::GuestPlayerId);
  CHECK(session.field.stage().script().clipOf(entity) == PlayedClip{.clip = 41, .starts = 1});
  CHECK(session.field.stage().script().clipOf(*session.field.actors().guests().playerEntity(
            coop::GuestPlayerId)) == PlayedClip{.clip = 5, .starts = 1});

  // The other guests get it in the host's snapshot, the host's own course too.
  session.field.stage().holds().holdForScript(true);
  session.field.stage().script().animate(session.field.actors().partner().entity(), 43);
  const auto snapshot = makeCoopSnapshot(session.field, "room", 7, 0);
  REQUIRE(snapshot);
  const auto actionOf = [&](std::uint16_t id) {
    const auto found = std::ranges::find(snapshot->entities, id, &coop::EntityState::networkId);
    REQUIRE(found != snapshot->entities.end());
    return found->action;
  };
  CHECK(actionOf(1) == std::nullopt);
  CHECK(actionOf(2) == coop::ActionClip{.clip = 43, .starts = 1});
  CHECK(actionOf(3) == coop::ActionClip{.clip = 5, .starts = 1});
  CHECK(actionOf(4) == coop::ActionClip{.clip = 41, .starts = 1});

  // The course ends on the guest: no clip left, and the partner follows its player again.
  guest.field.stage().script().releaseClip(guest.field.actors().partner().entity());
  guest.field.stage().script().releaseClip(guest.field.actors().host().entity());
  guest.field.stage().holds().holdForScript(false);
  const auto after = guest.guest.report(guest.field, false, 6);
  REQUIRE(after);
  REQUIRE(after->partner);
  CHECK_FALSE(after->partner->action);
  CHECK_FALSE(after->action);
  session.host.receive(coop::GuestPlayerId, *after, Millis{100});
  (void)session.host.tick(session.field, 1, std::nullopt, Millis{250});
  CHECK_FALSE(session.field.stage().script().clipOf(entity));
  CHECK_FALSE(session.field.stage().script().clipOf(
      *session.field.actors().guests().playerEntity(coop::GuestPlayerId)));
}

TEST_CASE("co-op training: two courses at one machine draw everyone where its game has it, ending "
          "in either order (#452)") {
  HostSession session;
  const glm::vec3 equipment{600.0F, 0.0F, 300.0F};
  const glm::vec3 placed{static_cast<float>(session.placed.x), 0.0F,
                         static_cast<float>(session.placed.z)};
  const glm::vec3 guestBack = placed + glm::vec3{200.0F, 0.0F, 0.0F};
  const glm::vec3 hostBack{0.0F, 0.0F, 200.0F};
  session.field.stage().holds().holdForScript(true);
  session.field.stage().script().place(session.field.actors().partner().entity(), equipment);
  session.field.stage().script().animate(session.field.actors().partner().entity(), 41);
  coop::PlayerState state{
      .player = coop::GuestPlayerId,
      .sequence = 3,
      .epoch = session.placed.epoch,
      .mapId = "room",
      .x = session.placed.x,
      .y = 0,
      .z = session.placed.z,
      .partner = coop::HeldPartner{.x = 600, .z = 300, .action = coop::ActionClip{.clip = 41}}};
  std::int64_t sent = 50;
  std::int64_t now = 200;
  const auto hear = [&] {
    session.host.receive(coop::GuestPlayerId, state, Millis{sent});
    (void)session.host.tick(session.field, 1, std::nullopt, Millis{now});
    session.field.tick(1.0F / 60.0F);
    ++state.sequence;
    sent += 50;
    now += 200;
  };
  const auto entityAt = [&](coop::PlayerId owner, coop::EntityRole role) {
    return snapshotPosition(session.field, owner, role);
  };
  const auto everyoneWhereTheirGameHasThem = [&](glm::vec3 hostPartner, glm::vec3 guestPartner) {
    const auto partner = session.field.actors().guests().partner(coop::GuestPlayerId);
    const auto body = session.field.actors().guests().player(coop::GuestPlayerId);
    REQUIRE(partner);
    REQUIRE(body);
    CHECK(glm::distance(partner->position, guestPartner) < 1.0F);
    CHECK(glm::distance(body->position, placed) < 1.0F);
    CHECK(glm::distance(session.field.actors().partner().state().position, hostPartner) < 1.0F);
    CHECK(glm::distance(entityAt(coop::GuestPlayerId, coop::EntityRole::Partner), guestPartner) <
          1.5F);
    CHECK(glm::distance(entityAt(coop::GuestPlayerId, coop::EntityRole::Player), placed) < 1.5F);
    CHECK(glm::distance(entityAt(coop::HostPlayerId, coop::EntityRole::Partner), hostPartner) <
          1.5F);
  };
  const auto guestEnds = [&] {
    state.partner->x = static_cast<std::int32_t>(guestBack.x);
    state.partner->z = static_cast<std::int32_t>(guestBack.z);
    state.partner->action.reset();
  };
  const auto hostEnds = [&] {
    session.field.stage().script().releaseClip(session.field.actors().partner().entity());
    session.field.stage().holds().holdForScript(false);
    session.field.stage().script().place(session.field.actors().partner().entity(), hostBack);
  };

  hear();
  everyoneWhereTheirGameHasThem(equipment, equipment);
  SUBCASE("the guest's course ends first") {
    guestEnds();
    hear();
    everyoneWhereTheirGameHasThem(equipment, guestBack);
    hostEnds();
    hear();
    everyoneWhereTheirGameHasThem(session.field.actors().partner().state().position, guestBack);
  }
  SUBCASE("the host's course ends first") {
    hostEnds();
    const glm::vec3 hostPartner = session.field.actors().partner().state().position;
    hear();
    everyoneWhereTheirGameHasThem(session.field.actors().partner().state().position, equipment);
    CHECK(glm::distance(hostPartner, hostBack) < 1.0F);
    guestEnds();
    hear();
    everyoneWhereTheirGameHasThem(session.field.actors().partner().state().position, guestBack);
  }
}

TEST_CASE("co-op training: a held partner reported far from its player is not drawn there") {
  HostSession session;
  coop::PlayerState state{.player = coop::GuestPlayerId,
                          .sequence = 3,
                          .epoch = session.placed.epoch,
                          .mapId = "room",
                          .x = session.placed.x,
                          .y = 0,
                          .z = session.placed.z,
                          .partner = coop::HeldPartner{.x = session.placed.x + 5000,
                                                       .z = session.placed.z,
                                                       .action = coop::ActionClip{.clip = 41}}};
  session.host.receive(coop::GuestPlayerId, state, Millis{50});
  (void)session.host.tick(session.field, 1, std::nullopt, Millis{200});
  session.field.tick(1.0F / 60.0F);
  const auto partner = session.field.actors().guests().partner(coop::GuestPlayerId);
  REQUIRE(partner);
  CHECK(partner->position.x < static_cast<float>(session.placed.x) + 1000.0F);
  CHECK_FALSE(session.field.stage().script().clipOf(
      *session.field.actors().guests().partnerEntity(coop::GuestPlayerId)));
}

TEST_CASE("co-op partners: the host draws a guest's partner where the guest's game has it (#411)") {
  HostSession session;
  GuestSession guest{session.placed};
  coop::test::CoopPair pair;
  REQUIRE(pair.connect());
  (void)coop::test::CoopPair::drain(pair.host());
  (void)coop::test::CoopPair::drain(pair.guest());
  // The guest's states travel over the link, 50 ms apart, as its game reports them.
  std::uint64_t tick = 0;
  const auto report = [&] {
    tick += 3;
    const auto state = guest.guest.report(guest.field, false, tick);
    REQUIRE(state);
    pair.deliver(pair.guest(), *state, 50);
    for (const coop::Message& message : coop::test::CoopPair::drain(pair.host())) {
      session.host.receive(coop::GuestPlayerId, message, pair.now());
    }
  };
  const auto hostCopy = [&] {
    (void)session.host.tick(session.field, 1, std::nullopt, pair.now() + Millis{200});
    session.field.tick(1.0F / 60.0F);
    const auto partner = session.field.actors().guests().partner(coop::GuestPlayerId);
    REQUIRE(partner);
    return partner->position;
  };

  // The guest's partner stands where its own game moved it, unheld, away from where a follow of
  // the host's would put it.
  const glm::vec3 wandered{static_cast<float>(session.placed.x) + 300.0F, 0.0F, 450.0F};
  guest.field.actors().spacing().placeAt(guest.field.actors().partner().entity(), wandered, 1.0F);
  for (int i = 0; i < 6; ++i) {
    report();
  }
  const auto state = guest.guest.report(guest.field, false, tick + 3);
  REQUIRE(state);
  REQUIRE(state->partner);
  CHECK_FALSE(state->partner->action);
  // The host's copy stands there: a battle starting now places the guest's partner where its
  // player sees it, and the host's snapshot shows it there to every other guest.
  CHECK(glm::distance(hostCopy(), wandered) < 1.0F);
  CHECK_FALSE(session.field.stage().script().clipOf(
      *session.field.actors().guests().partnerEntity(coop::GuestPlayerId)));
  const auto snapshot = makeCoopSnapshot(session.field, "room", 9, 0);
  REQUIRE(snapshot);
  const auto copy = std::ranges::find(snapshot->entities, 4, &coop::EntityState::networkId);
  REQUIRE(copy != snapshot->entities.end());
  CHECK(std::abs(static_cast<float>(copy->x) - wandered.x) <= 1.0F);
  CHECK(std::abs(static_cast<float>(copy->z) - wandered.z) <= 1.0F);

  // It walks on in the guest's game: the host's copy goes along, drawn between the states.
  const glm::vec3 next = wandered + glm::vec3{0.0F, 0.0F, 200.0F};
  guest.field.actors().spacing().placeAt(guest.field.actors().partner().entity(), next, 1.0F);
  for (int i = 0; i < 6; ++i) {
    report();
  }
  CHECK(glm::distance(hostCopy(), next) < 1.0F);
}
