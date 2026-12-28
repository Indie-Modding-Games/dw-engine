#include <EvolutionAdapter.hpp>
#include <EvolutionResult.hpp>
#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <PartnerState.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

#include "EvolutionRig.hpp"

using dwe::game::evolution::EvolutionReason;
using dwe::game::partner::EventKind;
using dwe::game::partner::Stat;
using dwe::session::testing::errorOf;
using namespace evolution_rig;

TEST_CASE("back from the virus form, the rebuilt stats are set and clamped to each stat's limit") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  changePartner(*session, [](PartnerState& state) {
    state.species = "scum";
    for (const Stat stat : dwe::game::partner::AllStats) {
      const bool hpOrMp = stat == Stat::Hp || stat == Stat::Mp;
      state.stats.base[stat] = hpOrMp ? HighHpMp : HighStat;
    }
    state.virusBackup = {.species = "agum", .stats = state.stats.base};
  });
  REQUIRE(adapter->parts().actions.returnFromVirus(*session));
  const PartnerState& after = session->partner().state();
  CHECK(after.species == "agum");
  const auto& limits = session->rules().partnerRules().care.limits;
  CHECK(after.stats.base[Stat::Hp] == limits.hpMpMax);
  CHECK(after.stats.base[Stat::Mp] == limits.hpMpMax);
  CHECK(after.stats.base[Stat::Offense] == limits.statMax);
  CHECK(after.stats.base[Stat::Brain] == limits.statMax);
  CHECK(after.stats.currentHp <= after.stats.base[Stat::Hp]);
}

TEST_CASE("without a kept form, there is no way back from the virus form") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  changePartner(*session, [](PartnerState& state) {
    state.species = "scum";
    state.virusBackup = {};
  });
  CHECK_FALSE(adapter->parts().actions.returnFromVirus(*session));
  CHECK(session->partner().state().species == "scum");
}

TEST_CASE(
    "an evolution item turns the partner into its form and adds the evolution's stat change") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  const PartnerState before = session->partner().state();
  REQUIRE(adapter->parts().actions.useItem(*session, "giga_hand"));
  const PartnerState& after = session->partner().state();
  CHECK(after.species == "ggdr");
  const auto evolutions = adapter->parts().record.takeEvolutions();
  REQUIRE(evolutions.size() == 1);
  CHECK(evolutions.front().reason == EvolutionReason::Item);
  const std::int32_t gain = std::min(evolutions.front().statChange.offense,
                                     session->rules().partnerRules().care.limits.statGainMax);
  CHECK(after.stats.base[Stat::Offense] == before.stats.base[Stat::Offense] + gain);
  CHECK(after.weight == evolutions.front().weight);
}

TEST_CASE("an event script's evolution needs a form of the tables") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  CHECK_FALSE(adapter->parts().actions.evolveByScript(*session, "nobody").has_value());
  const auto evolved = adapter->parts().actions.evolveByScript(*session, "species_b");
  REQUIRE_MESSAGE(evolved.has_value(), errorOf(evolved));
  CHECK(*evolved);
  CHECK(session->partner().state().species == "species_b");
}

TEST_CASE(
    "the developer menu's evolution list has every form of the tables, and each one evolves") {
  // The dev menu's evolve page lists cheatTargets and runs evolve("<id>") (evolveByCheat) for the
  // one picked: every form with a row, the level-less one too, and none the command refuses.
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  const std::vector<std::string> targets = adapter->parts().catalog.cheatTargets();
  CHECK(targets.size() == dwe::game::evolution::testing::FixtureForms.size());
  CHECK(std::ranges::contains(targets, "scum"));
  CHECK(std::ranges::contains(targets, "mtet"));
  CHECK(std::ranges::contains(targets, "species_g"));
  for (const std::string& target : targets) {
    const auto evolved = adapter->parts().actions.evolveByCheat(*session, target);
    REQUIRE_MESSAGE(evolved.has_value(), errorOf(evolved));
    CHECK_MESSAGE(*evolved, target);
    CHECK(session->partner().state().species == target);
  }
}

TEST_CASE("the developer's evolve refuses a form with no model and keeps the partner as it was") {
  // A tester evolved a Tyrannomon into WereGarurumon (a cut form: a row, no bones, no model): the
  // status said WereGarurumon while the field kept drawing Tyrannomon. The menu no longer lists it
  // and evolve("<id>") refuses it.
  const TestPacks packs;
  TableFixture fixture;
  fixture.form("mtet").boneCount = 0;
  fixture.evolution.paths.at(static_cast<std::size_t>(TableFixture::index("mtet")) - 1).from = {
      std::string{"ggdr"}};
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  const std::string before = session->partner().state().species;
  CHECK_FALSE(std::ranges::contains(adapter->parts().catalog.cheatTargets(), "mtet"));
  CHECK(adapter->parts().catalog.drawnSpecies("mtet") == "ggdr");
  CHECK(adapter->parts().catalog.drawnSpecies("agum") == "agum");
  CHECK(adapter->parts().catalog.drawnSpecies("nobody") == "nobody");
  const auto evolved = adapter->parts().actions.evolveByCheat(*session, "mtet");
  REQUIRE_MESSAGE(evolved.has_value(), errorOf(evolved));
  CHECK_FALSE(*evolved);
  CHECK(session->partner().state().species == before);
}

namespace {

// How many evolutions (Evolved) the partner reported since the last call, routed as after any
// command: each one starts the field's evolution scene and with it the evolving bubble (apps/game:
// evolution_scene.hpp).
std::size_t evolvedEvents(GameSession& session) {
  session.care().afterCommand();
  return static_cast<std::size_t>(std::ranges::count(session.care().takePartnerEvents(),
                                                     EventKind::Evolved,
                                                     &dwe::game::partner::PartnerEvent::kind));
}

} // namespace

TEST_CASE("every way to evolve reports one evolution, which the field shows with its scene") {
  // partner_impl.c: tickConditions (natural and virus), item.c: handleEvoItems, partner.c (back
  // from the virus form) and the event scripts (and the console's evolve) all set the partner's
  // state 13: partnerTickEvolving, and its bubble (main/evl.c:47).
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  static_cast<void>(evolvedEvents(*session));

  SUBCASE("natural") {
    changePartner(*session, [](PartnerState& state) {
      state.species = "bota";
      state.evolution.hours = BabyHours;
    });
    static_cast<void>(evolvedEvents(*session));
    session->clock().setSpeed(1.0);
    session->tick(0.1);
    CHECK(session->partner().state().species == "koro");
  }
  SUBCASE("item") {
    REQUIRE(adapter->parts().actions.useItem(*session, "giga_hand"));
  }
  SUBCASE("event script or console") {
    REQUIRE(adapter->parts().actions.evolveByScript(*session, "species_b").value_or(false));
  }
  SUBCASE("virus and back") {
    adapter->routePartnerEvent(*session, {.kind = EventKind::VirusBarFull, .value = 0});
    CHECK(session->partner().state().species == "scum");
    CHECK(evolvedEvents(*session) == 1);
    REQUIRE(adapter->parts().actions.returnFromVirus(*session));
    CHECK(session->partner().state().species == "agum");
  }
  CHECK(evolvedEvents(*session) == 1);
}

TEST_CASE("a room that names another map counts as it for the special evolutions") {
  const TestPacks packs{{"data/maps.yaml", R"(maps:
- {id: burrow, index: 300, filename: BURROW, images_8bpp: 1, images_4bpp: 0, flags: 0, sound_id: 0,
   fixed_time_of_day: true, has_npcs: false, doors: null, toilet: null, loading_name: 0,
   evolves_as: mayo02}
- {id: cellar, index: 301, filename: CELLAR, images_8bpp: 1, images_4bpp: 0, flags: 0, sound_id: 0,
   fixed_time_of_day: true, has_npcs: false, doors: null, toilet: null, loading_name: 0}
doors: []
toilets: []
map_names: [Burrow]
light_updates: []
)"}};
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  const auto& catalog = adapter->parts().catalog;
  CHECK(catalog.evolutionMap("burrow") == "mayo02");
  CHECK(catalog.evolutionMap("cellar") == "cellar");
  CHECK(catalog.evolutionMap("nowhere") == "nowhere");
}
