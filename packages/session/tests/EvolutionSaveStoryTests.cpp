#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <PartnerState.hpp>
#include <SessionFieldFacts.hpp>
#include <StoryAdapter.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <ostream>
#include <string>

#include "EvolutionRig.hpp"

using dwe::game::partner::EventKind;
using dwe::game::partner::Stat;
using dwe::session::FirstRaisedTrigger;
using dwe::session::testing::errorOf;
using dwe::session::testing::GameHourPerSecond;
using namespace evolution_rig;

TEST_CASE("the evolution state goes in the save and comes back") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* saving = nullptr;
  auto saved = sessionWithEvolution(packs, fixture, saving);
  REQUIRE(saving->parts().actions.useItem(*saved, "giga_hand"));
  auto file = saved->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  REQUIRE(file->sections.contains("evolution"));

  EvolutionAdapter* loading = nullptr;
  auto loaded = sessionWithEvolution(packs, fixture, loading);
  const auto read = loaded->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loading->parts().record.state().raised == saving->parts().record.state().raised);
  CHECK(loaded->partner().state().species == "ggdr");
}

TEST_CASE("the evolution adapter registers the evolution section's check") {
  const TestPacks packs;
  const TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  CHECK_FALSE(
      session->rules().store().setValue("evolution", "check_hours.baby", "soon").has_value());
}

TEST_CASE(
    "the story owns the raised forms: an evolution and a rebirth raise their triggers, and a guard sees them") {
  const TestPacks packs;
  const TableFixture fixture;
  const auto made = sessionWithStory(packs, fixture);
  const auto target = TableFixture::index("species_b");
  CHECK_FALSE(made.story->record().raised(target));

  const auto evolved = made.evolution->parts().actions.evolveByScript(*made.session, "species_b");
  REQUIRE_MESSAGE(evolved.has_value(), errorOf(evolved));
  CHECK(*evolved);
  CHECK(made.story->record().raised(target));
  const dwe::game::field::GuardFacts facts =
      dwe::session::fieldGuardFacts(*made.session, nullptr, nullptr, *made.story);
  CHECK(facts.triggers(FirstRaisedTrigger + target) == std::optional<bool>{true});

  // evolution.c: reincarnatePartner raises the new baby.
  const auto baby = TableFixture::index("bota");
  CHECK_FALSE(made.story->record().raised(baby));
  changePartner(*made.session, [](PartnerState& state) { state.species = "bota"; });
  made.evolution->routePartnerEvent(*made.session, {.kind = EventKind::Reborn});
  CHECK(made.story->record().raised(baby));
  CHECK(facts.triggers(FirstRaisedTrigger + baby) == std::optional<bool>{true});

  // A form a script raised in the story is one the rules see as raised.
  const auto scripted = TableFixture::index("kune");
  REQUIRE(made.story->state().setTrigger(FirstRaisedTrigger + scripted, true).has_value());
  REQUIRE(
      made.evolution->parts().actions.evolveByScript(*made.session, "species_d").value_or(false));
  CHECK(made.evolution->parts().record.state().raised.contains(scripted));
}

TEST_CASE("a species past the raised triggers is kept apart, and a new game clears it") {
  const TestPacks packs;
  const TableFixture fixture;
  const auto made = sessionWithStory(packs, fixture);
  // The hidden content's partners are numbered from 0x3f: no trigger of their own.
  constexpr std::int32_t Hidden = dwe::session::RaisedSpeciesLimit + 2;
  CHECK_FALSE(made.story->record().raised(Hidden));
  made.story->record().markRaised(Hidden);
  CHECK(made.story->record().raised(Hidden));
  CHECK(made.story->record().raisedSpecies().contains(Hidden));
  CHECK_FALSE(made.story->state().trigger(FirstRaisedTrigger + Hidden).value_or(false));
  REQUIRE(made.story->startNewGame(*made.session).has_value());
  CHECK_FALSE(made.story->record().raised(Hidden));
}

TEST_CASE("a save without the story section raises the forms its evolution section kept") {
  const TestPacks packs;
  const TableFixture fixture;
  const auto saved = sessionWithStory(packs, fixture);
  REQUIRE(
      saved.evolution->parts().actions.evolveByScript(*saved.session, "species_b").value_or(false));
  auto file = saved.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  file->sections.erase(std::string{dwe::session::StorySaveName});

  const auto loaded = sessionWithStory(packs, fixture);
  const auto read = loaded.session->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loaded.story->record().raised(TableFixture::index("species_b")));
  CHECK(loaded.story->record().raisedSpecies() == saved.story->record().raisedSpecies());
}

TEST_CASE("the chart's outlook names the form the next check evolves the partner into") {
  const TestPacks packs;
  TableFixture fixture;
  fixture.setPath("koro", {"agum", "kune"});
  fixture.requirement("agum").weight = 50;
  fixture.requirement("kune").offense = dwe::game::evolution::FavouredStat;
  EvolutionAdapter* adapter = nullptr;
  auto session = sessionWithEvolution(packs, fixture, adapter);
  changePartner(*session, [](PartnerState& state) {
    state.species = "koro";
    state.evolution.hours = 23;
    state.weight = 0;
    state.stats.base[Stat::Offense] = HighStat;
  });
  const auto outlook = adapter->parts().actions.outlook(*session);
  REQUIRE(outlook.has_value());
  CHECK_FALSE(outlook->due());
  REQUIRE(outlook->targets.size() == 2);
  CHECK_FALSE(outlook->targets.at(0).passes());
  CHECK(outlook->targets.at(1).passes());
  CHECK(outlook->next == TableFixture::index("kune"));
  session->clock().setSpeed(GameHourPerSecond);
  session->tick(1.0);
  CHECK(session->partner().state().species == "kune");
}
