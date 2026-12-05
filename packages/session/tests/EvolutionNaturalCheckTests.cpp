#include <EvolutionAdapter.hpp>
#include <EvolutionResult.hpp>
#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <PartnerState.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <ostream>
#include <string>

#include "EvolutionRig.hpp"

using dwe::game::evolution::EvolutionReason;
using dwe::game::partner::EventKind;
using dwe::session::testing::GameHourPerSecond;
using namespace evolution_rig;

TEST_CASE("the evolution adapter marks the first partner as raised on a new game") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  CHECK(adapter->record().state().raised.contains(TableFixture::index("agum")));
  CHECK(adapter->record().state().raised.size() == 1);
}

TEST_CASE(
    "a baby evolves when the clock's hour brings its counter to the check hour, and the session autosaves") {
  const TestPacks packs;
  const TableFixture fixture;
  MemorySaveStorage storage;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter, &storage);
  changePartner(*session, [](PartnerState& state) {
    state.species = "bota";
    state.evolution.hours = BabyHours - 1;
  });
  session->clock().setSpeed(GameHourPerSecond);
  session->tick(1.0);
  CHECK(session->partner().state().species == "koro");
  // The level changed, so the counter starts again.
  CHECK(session->partner().state().evolution.hours == 0);
  CHECK(adapter->record().state().raised.contains(TableFixture::index("koro")));
  const auto evolutions = adapter->record().takeEvolutions();
  REQUIRE(evolutions.size() == 1);
  CHECK(evolutions.front().reason == EvolutionReason::Normal);
  CHECK(autosavedFor(*session, AutosaveReason::Evolution));
}

TEST_CASE("the natural check runs on every frame of the game clock, not only when an hour begins") {
  // partner_impl.c: tickConditions.
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  changePartner(*session, [](PartnerState& state) {
    state.species = "bota";
    state.evolution.hours = BabyHours;
  });
  session->clock().setSpeed(1.0);
  session->tick(0.1);
  CHECK(session->partner().state().species == "koro");
}

TEST_CASE("a due natural evolution is not held by the hour after loading or waking") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  const std::int32_t hour = session->clock().time().hour;
  changePartner(*session, [hour](PartnerState& state) {
    state.species = "bota";
    state.evolution.hours = BabyHours;
    state.life.protectedHour = hour;
  });
  session->clock().setSpeed(1.0);
  session->tick(0.1);
  CHECK(session->partner().state().species == "koro");
  CHECK(adapter->record().takeEvolutions().size() == 1);
}

TEST_CASE("no natural evolution while the field's palette fades between times of day") {
  // partner_impl.c: tickConditions returns early while map.c: isInDaytimeTransition is 0.
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  changePartner(*session, [](PartnerState& state) {
    state.species = "bota";
    state.evolution.hours = BabyHours;
  });
  bool fading = true;
  adapter->sources().setDaytimeFade([&fading] { return fading; });
  session->clock().setSpeed(1.0);
  session->tick(0.1);
  CHECK(session->partner().state().species == "bota");
  CHECK(adapter->record().takeEvolutions().empty());
  // Once the fade ends, the next frame's check takes the evolution.
  fading = false;
  session->tick(0.1);
  CHECK(session->partner().state().species == "koro");
}

TEST_CASE("no evolution before the check hour: the partner's counter keeps counting") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  changePartner(*session, [](PartnerState& state) {
    state.species = "bota";
    state.evolution.hours = 0;
  });
  session->clock().setSpeed(GameHourPerSecond);
  session->tick(1.0);
  CHECK(session->partner().state().species == "bota");
  CHECK(session->partner().state().evolution.hours == 1);
  CHECK(adapter->record().takeEvolutions().empty());
}

TEST_CASE("the full virus bar turns the partner into the virus form and keeps its form and stats") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  const PartnerState before = session->partner().state();
  adapter->routePartnerEvent(*session, {.kind = EventKind::VirusBarFull, .value = 0});
  const PartnerState& after = session->partner().state();
  CHECK(after.species == "scum");
  CHECK(after.virusBackup.species == "agum");
  CHECK(after.virusBackup.stats == before.stats.base);
  CHECK(after.toilet.virusBar == 0);
}

TEST_CASE(
    "the virus bar filling in the hour the counter reaches the check hour wins over the natural evolution") {
  // partner_impl.c: tickConditions checks the virus bar after the natural evolution, and its target
  // wins.
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  const std::int32_t barLimit = session->rules().partnerRules().care.toilet.virusBarLimit;
  changePartner(*session, [&](PartnerState& state) {
    state.species = "bota";
    state.evolution.hours = BabyHours - 1;
    state.toilet.virusBar = barLimit;
  });
  session->clock().setSpeed(GameHourPerSecond);
  session->tick(1.0);
  const PartnerState& after = session->partner().state();
  CHECK(after.species == "scum");
  CHECK(after.virusBackup.species == "bota");
  const auto evolutions = adapter->record().takeEvolutions();
  REQUIRE(evolutions.size() == 1);
  CHECK(evolutions.front().reason == EvolutionReason::Virus);
}
