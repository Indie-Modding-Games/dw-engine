#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <PartnerState.hpp>
#include <PoopAdapter.hpp>
#include <ScriptVm.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>
#include <StoryServiceOrders.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

using dwe::game::evolution::testing::TableFixture;
using dwe::game::partner::EvolutionCounters;
using dwe::game::partner::PartnerState;
using dwe::session::EvolutionWind;
using dwe::session::SessionSystem;
using dwe::session::StoryAdapter;
using dwe::session::testing::errorOf;
using dwe::session::testing::newGameWith;
using dwe::session::testing::TestPacks;

namespace {

struct ServiceSession {
  std::unique_ptr<dwe::session::GameSession> session;
  StoryAdapter* story = nullptr;
  dwe::session::EvolutionAdapter* evolution = nullptr;
  dwe::session::PoopAdapter* poop = nullptr;
};

ServiceSession serviceSession(const TestPacks& packs, const TableFixture& fixture) {
  auto story =
      std::make_unique<StoryAdapter>(dwe::session::StoryAdapterDesc{.files = &packs.files()});
  auto evolution = dwe::session::testing::evolutionAdapter(packs, fixture);
  auto poop = std::make_unique<dwe::session::PoopAdapter>();
  auto orders = std::make_unique<dwe::session::StoryGameOrders>(dwe::session::StoryGameOrdersDesc{
      .files = &packs.files(), .story = story.get(), .evolution = evolution.get()});
  orders->attachPoop(poop.get());
  ServiceSession made{
      .session = nullptr, .story = story.get(), .evolution = evolution.get(), .poop = poop.get()};
  std::vector<std::unique_ptr<SessionSystem>> systems;
  systems.push_back(std::move(story));
  systems.push_back(std::move(evolution));
  systems.push_back(std::move(poop));
  systems.push_back(std::move(orders));
  made.session = newGameWith(packs, std::move(systems));
  return made;
}

void runServiceOrders(StoryAdapter& story, std::string_view code) {
  REQUIRE(story.vm() != nullptr);
  const auto ran = story.vm()->runString(code, "service orders test");
  REQUIRE_MESSAGE(ran.has_value(), errorOf(ran));
}

PartnerState withCounters(std::int32_t hours, std::int32_t lifetime) {
  PartnerState partner;
  partner.evolution = EvolutionCounters{.hours = hours};
  partner.life.remainingLifetime = lifetime;
  partner.life.age = 3;
  return partner;
}

} // namespace

TEST_CASE("winding the evolution check lives the hours left to it, if the partner has them") {
  PartnerState partner = withCounters(10, 200);
  CHECK(dwe::session::windToEvolutionCheck(partner, 58, false) == EvolutionWind::Wound);
  CHECK(partner.evolution.hours == 58);
  CHECK(partner.life.remainingLifetime == 152);
  CHECK(partner.life.age == 5);

  PartnerState reached = withCounters(58, 200);
  CHECK(dwe::session::windToEvolutionCheck(reached, 58, false) == EvolutionWind::NoCheckAhead);
  PartnerState noCheck = withCounters(10, 200);
  CHECK(dwe::session::windToEvolutionCheck(noCheck, std::nullopt, false) ==
        EvolutionWind::NoCheckAhead);
  PartnerState held = withCounters(10, 200);
  CHECK(dwe::session::windToEvolutionCheck(held, 58, true) == EvolutionWind::NoCheckAhead);
  PartnerState old = withCounters(10, 48);
  CHECK(dwe::session::windToEvolutionCheck(old, 58, false) == EvolutionWind::WouldEndLife);
  CHECK(old.evolution.hours == 10);
  CHECK(old.life.remainingLifetime == 48);
}

TEST_CASE("the service orders evolve the partner, clear the piles and see the mounted packs") {
  const TestPacks packs;
  const TableFixture fixture;
  const ServiceSession game = serviceSession(packs, fixture);

  runServiceOrders(*game.story, "assert(story.evolve_partner('species_b'))");
  CHECK(game.session->partner().state().species == "species_b");
  runServiceOrders(*game.story, "assert(not pcall(story.evolve_partner, 'nobody'))");

  game.poop->routePartnerEvent(
      *game.session, {.kind = dwe::game::partner::EventKind::PoopedOnGround, .value = 12});
  REQUIRE(game.poop->store().placePending(*game.session, "map/test", {.x = 40, .y = 40}, 0));
  REQUIRE(game.poop->store().onMap("map/test").size() == 1);
  runServiceOrders(*game.story, "story.clear_island_poop()");
  CHECK(game.poop->store().onMap("map/test").empty());

  runServiceOrders(*game.story,
                   "assert(story.pack_mounted('base'))\nassert(not story.pack_mounted('nope'))");
  runServiceOrders(*game.story,
                   "local wind = story.wind_evolution_check()\n"
                   "assert(wind == 'wound' or wind == 'no_check' or wind == 'no_life')");
}
