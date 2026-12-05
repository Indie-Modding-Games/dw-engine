#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <PartnerState.hpp>

#include <doctest/doctest.h>

#include <optional>
#include <ostream>
#include <string>

#include "EvolutionRig.hpp"

using dwe::game::partner::EventKind;
using dwe::session::testing::errorOf;
using namespace evolution_rig;

TEST_CASE("hold to cancel: the periodic check's evolution waits for its scene to apply it") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  adapter->hold().setHoldNaturalEvolutions(true);
  changePartner(*session, [](PartnerState& state) {
    state.species = "bota";
    state.evolution.hours = BabyHours;
  });
  session->clock().setSpeed(1.0);
  session->tick(0.1);
  CHECK(session->partner().state().species == "bota");
  CHECK(adapter->hold().heldTarget() == std::optional<std::string>{"koro"});
  CHECK(adapter->record().takeEvolutions().empty());
  session->tick(0.1);
  CHECK(adapter->hold().heldTarget() == std::optional<std::string>{"koro"});
  adapter->actions().commitHeld(*session);
  CHECK(session->partner().state().species == "koro");
  CHECK_FALSE(adapter->hold().heldTarget());
  CHECK(adapter->record().takeEvolutions().size() == 1);
}

TEST_CASE("hold to cancel: a stopped evolution keeps the partner and comes back after a sleep") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  adapter->hold().setHoldNaturalEvolutions(true);
  changePartner(*session, [](PartnerState& state) {
    state.species = "bota";
    state.evolution.hours = BabyHours;
  });
  session->clock().setSpeed(1.0);
  session->tick(0.1);
  REQUIRE(adapter->hold().heldTarget());
  adapter->hold().cancelHeld();
  CHECK_FALSE(adapter->hold().heldTarget());
  CHECK(adapter->hold().checkPaused());
  CHECK(session->partner().state().species == "bota");
  CHECK(session->partner().state().evolution.hours == BabyHours);
  for (int frame = 0; frame < 5; ++frame) {
    session->tick(0.1);
  }
  CHECK_FALSE(adapter->hold().heldTarget());
  CHECK(session->partner().state().species == "bota");
  adapter->routePartnerEvent(*session, {.kind = EventKind::Slept});
  CHECK_FALSE(adapter->hold().checkPaused());
  session->tick(0.1);
  CHECK(adapter->hold().heldTarget() == std::optional<std::string>{"koro"});
  adapter->actions().commitHeld(*session);
  CHECK(session->partner().state().species == "koro");
}

TEST_CASE("hold to cancel: a story script's evolution applies at once and cannot be stopped") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  adapter->hold().setHoldNaturalEvolutions(true);
  const auto evolved = adapter->actions().evolveByScript(*session, "species_b");
  REQUIRE_MESSAGE(evolved.has_value(), errorOf(evolved));
  CHECK(session->partner().state().species == "species_b");
  CHECK_FALSE(adapter->hold().heldTarget());
}

TEST_CASE("hold to cancel off: the periodic check's evolution applies at once, as the original") {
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
  CHECK_FALSE(adapter->hold().heldTarget());
  adapter->hold().cancelHeld();
  CHECK_FALSE(adapter->hold().checkPaused());
}
