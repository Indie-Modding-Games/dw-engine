#include <dwe/game/evolution/evolution.hpp>
#include <dwe/game/evolution/state.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

#include "fixture.hpp"

// A made-up table with the original's shape: one line from a fresh baby to an ultimate, branching
// on every requirement group (care, weight, stats, one bonus), the battle-count paths, the rookie
// fallback, the specials, the items, the virus form and rebirth, all through the real rules.
namespace dwe::game::evolution {

namespace {

using testing::inputsOf;
using testing::TableFixture;
using testing::valueOf;
using testing::withRolls;

constexpr std::uint64_t Seed = 23;

struct Asked {
  std::int32_t hp = NoRequirement;
  std::int32_t mp = NoRequirement;
  std::int32_t offense = NoRequirement;
  std::int32_t defense = NoRequirement;
  std::int32_t brains = NoRequirement;
};

// The requirement groups of a row: care mistakes, weight and the bonus lines.
struct Groups {
  std::int32_t care = NoRequirement;
  std::int32_t weight = NoRequirement;
  std::int32_t discipline = NoRequirement;
  std::int32_t happiness = NoRequirement;
  std::int32_t battles = NoRequirement;
  std::int32_t flags = 0;
};

constexpr std::int32_t CareMax = CareIsMaximumFlag;

void require(TableFixture& fixture, std::string_view target, const Asked& asked,
             const Groups& groups) {
  assets::EvolutionRequirementEntry& entry = fixture.requirement(target);
  entry.hp = asked.hp;
  entry.mp = asked.mp;
  entry.offense = asked.offense;
  entry.defense = asked.defense;
  entry.speed = NoRequirement;
  entry.brain = asked.brains;
  entry.care = groups.care;
  entry.weight = groups.weight;
  entry.discipline = groups.discipline;
  entry.happiness = groups.happiness;
  entry.battles = groups.battles;
  entry.flags = groups.flags;
}

TableFixture mimicTable() {
  TableFixture fixture;
  require(fixture, "agum", {.offense = FavouredStat},
          {.care = 5, .weight = 15, .discipline = 30, .flags = CareMax});
  require(fixture, "species_c", {.brains = FavouredStat},
          {.care = 5, .weight = 15, .happiness = 30, .flags = CareMax});
  require(fixture, "bird", {.offense = 100, .defense = 80},
          {.care = 3, .weight = 20, .discipline = 80, .flags = CareMax});
  require(fixture, "species_b", {.offense = 100},
          {.care = 3, .weight = 30, .battles = 30, .flags = CareMax});
  require(fixture, "vegi", {.offense = 50},
          {.care = 10, .weight = 40, .battles = 5, .flags = BattlesAreMaximumFlag});
  require(fixture, "dori", {.defense = 150},
          {.care = 1, .weight = 25, .happiness = 90, .flags = CareMax});
  require(fixture, "species_e", {.hp = 200, .offense = 300},
          {.care = 5, .weight = 45, .battles = 100, .flags = CareMax});
  fixture.setPath("koro", {"agum", "species_c"});
  fixture.setPath("agum", {"bird", "species_b", "vegi", "dori"});
  fixture.setPath("bird", {"species_e"});
  fixture.setPath("species_b", {"species_e"});
  fixture.evolution.itemTargets.push_back({.item = "mimic_crest", .index = 80, .target = "dori"});
  return fixture;
}

Species formOf(std::string_view id) {
  return TableFixture::index(id);
}

// A partner raised hour by hour: each hour runs the periodic check and takes what it gives.
struct Raising {
  explicit Raising(EvolutionInputs start = {}) : inputs{std::move(start)} {}

  EvolutionInputs inputs;
  EvolutionState state;
  ruleset::Random random{Seed};

  std::optional<Species> live(const Evolution& evolution, std::int32_t hours) {
    for (std::int32_t hour = 0; hour < hours; ++hour) {
      ++inputs.evolutionTimer;
      const NaturalCheck check =
          evolution.checkNatural(inputs, state, CheckSpan::hourly(1), random);
      inputs.evolutionTimer = check.evolutionTimer;
      if (check.evolution) {
        take(*check.evolution);
        return check.evolution->target;
      }
    }
    return std::nullopt;
  }

  void take(const EvolutionResult& result) {
    inputs.species = result.target;
    inputs.evolutionTimer = result.evolutionTimer;
    recordEvolution(state, result);
  }
};

EvolutionInputs rookieRaisedFor(std::string_view bonus) {
  EvolutionInputs inputs = inputsOf("agum", 71);
  inputs.stats = {.hp = 900, .mp = 600, .offense = 120, .defense = 90, .speed = 40, .brains = 30};
  inputs.weight = 20;
  if (bonus == "discipline") {
    inputs.discipline = 85;
  } else if (bonus == "battles") {
    inputs.weight = 30;
    inputs.battles = 40;
  }
  return inputs;
}

std::optional<Species> championOf(const Evolution& evolution, const EvolutionInputs& inputs) {
  Raising raising{inputs};
  return raising.live(evolution, 1);
}

} // namespace

TEST_CASE("the mimic table: a fresh baby walks its line to an ultimate by the battle-count path") {
  const Evolution evolution = mimicTable().makeEvolution();
  Raising raising{inputsOf("bota")};
  CHECK(raising.live(evolution, 6) == formOf("koro"));
  raising.inputs.stats = {
      .hp = 300, .mp = 300, .offense = 40, .defense = 20, .speed = 10, .brains = 10};
  raising.inputs.weight = 15;
  raising.inputs.discipline = 30;
  CHECK(raising.live(evolution, 24) == formOf("agum"));
  raising.inputs.stats = rookieRaisedFor("battles").stats;
  raising.inputs.weight = 30;
  raising.inputs.battles = 40;
  CHECK(raising.live(evolution, 72) == formOf("species_b"));
  raising.inputs.stats = {
      .hp = 2500, .mp = 900, .offense = 320, .defense = 200, .speed = 90, .brains = 80};
  raising.inputs.battles = 99;
  CHECK_FALSE(raising.live(evolution, 200));
  raising.inputs.battles = 100;
  CHECK(raising.live(evolution, 1) == formOf("species_e"));
  CHECK(raising.state.raised == std::set<Species>{formOf("koro"), formOf("agum"),
                                                  formOf("species_b"), formOf("species_e")});
}

TEST_CASE("the mimic table: an in-training partner takes the rookie its highest stat favours") {
  const Evolution evolution = mimicTable().makeEvolution();
  EvolutionInputs inputs = inputsOf("koro", 23);
  inputs.weight = 15;
  inputs.discipline = 30;
  inputs.happiness = 30;
  inputs.stats = {.hp = 100, .mp = 100, .offense = 50, .defense = 10, .speed = 10, .brains = 20};
  CHECK(championOf(evolution, inputs) == formOf("agum"));
  inputs.stats.brains = 60;
  CHECK(championOf(evolution, inputs) == formOf("species_c"));
  inputs.careMistakes = 6;
  inputs.weight = 30;
  CHECK_FALSE(championOf(evolution, inputs));
}

TEST_CASE("the mimic table: a rookie's champion follows care, weight, stats and its bonus") {
  const Evolution evolution = mimicTable().makeEvolution();
  CHECK(championOf(evolution, rookieRaisedFor("discipline")) == formOf("bird"));
  CHECK(championOf(evolution, rookieRaisedFor("battles")) == formOf("species_b"));
  EvolutionInputs neglected = inputsOf("agum", 71);
  neglected.stats = {.hp = 400, .mp = 200, .offense = 60, .defense = 10, .speed = 10, .brains = 5};
  neglected.weight = 50;
  neglected.careMistakes = 12;
  neglected.battles = 2;
  CHECK(championOf(evolution, neglected) == formOf("vegi"));
  neglected.battles = 6;
  CHECK_FALSE(championOf(evolution, neglected));
}

TEST_CASE(
    "the mimic table: of two passing champions the one whose asked stats average higher wins") {
  const Evolution evolution = mimicTable().makeEvolution();
  EvolutionInputs both = rookieRaisedFor("discipline");
  both.weight = 25;
  both.battles = 40;
  CHECK(championOf(evolution, both) == formOf("species_b"));
  both.stats.defense = 140;
  CHECK(championOf(evolution, both) == formOf("bird"));
}

TEST_CASE("the mimic table: a rookie that passes nothing falls back at the fallback hours") {
  const Evolution evolution = mimicTable().makeEvolution();
  Raising raising{inputsOf("agum", 71)};
  raising.inputs.weight = 70;
  raising.inputs.careMistakes = 30;
  CHECK_FALSE(raising.live(evolution, 24));
  CHECK(raising.live(evolution, 1) == formOf("nume"));
}

TEST_CASE("the mimic table: the specials on waking up and after a praise or a scold") {
  const Evolution evolution = mimicTable().makeEvolution(withRolls(testing::originalRules(), true));
  ruleset::Random random{Seed};
  EvolutionInputs bird = inputsOf("bird");
  bird.discipline = 100;
  bird.happiness = 100;
  CHECK(valueOf(evolution.wakeUp(bird, {}, random)).target == formOf("aird"));
  bird.tiredness = 10;
  CHECK_FALSE(evolution.wakeUp(bird, {}, random));
  EvolutionInputs vegi = inputsOf("vegi");
  vegi.discipline = 100;
  vegi.battles = 50;
  CHECK(valueOf(evolution.wakeUp(vegi, {}, random)).target == formOf("igam"));
  vegi.battles = 49;
  CHECK_FALSE(evolution.wakeUp(vegi, {}, random));

  constexpr PraiseScold Scold{.scolded = true, .disciplineBefore = 0, .happinessBefore = -100};
  CHECK(valueOf(evolution.praiseOrScold(inputsOf("agum"), {}, Scold, random)).target ==
        formOf("nani"));
  constexpr PraiseScold Praise{.scolded = false, .disciplineBefore = 50, .happinessBefore = 50};
  CHECK(valueOf(evolution.praiseOrScold(inputsOf("bird", 240), {}, Praise, random)).target ==
        formOf("veda"));
  CHECK_FALSE(evolution.praiseOrScold(inputsOf("bird", 239), {}, Praise, random));
}

TEST_CASE("the mimic table: items, the virus form and rebirth start the line again") {
  const Evolution evolution = mimicTable().makeEvolution();
  CHECK(valueOf(evolution.useItem(inputsOf("agum"), {}, "mimic_crest")).target == formOf("dori"));
  CHECK_FALSE(evolution.useItem(inputsOf("koro"), {}, "mimic_crest"));
  CHECK(valueOf(evolution.useItem(inputsOf("koro"), {}, "giga_hand")).target == formOf("ggdr"));

  EvolutionInputs sick = inputsOf("bird");
  const EvolutionResult virus = valueOf(evolution.fillVirusBar(sick, {}));
  CHECK(virus.target == formOf("scum"));
  CHECK(virus.reason == EvolutionReason::Virus);
  sick.species = virus.target;
  sick.virusBackup = VirusBackup{.species = formOf("bird"), .stats = {}};
  CHECK(valueOf(evolution.returnFromVirus(sick, {})).target == formOf("bird"));

  ruleset::Random random{Seed};
  Raising reborn;
  reborn.take(valueOf(evolution.rebirth(inputsOf("species_e", 90), random)));
  const std::set<Species> babies{formOf("bota"), formOf("puni"), formOf("poyo"), formOf("yura")};
  CHECK(babies.contains(reborn.inputs.species));
  reborn.inputs.evolutionTimer = 0;
  const std::optional<Species> inTraining = reborn.live(evolution, 6);
  CHECK(evolution.tables().levelOf(valueOf(inTraining)) == Level::InTraining);
}

} // namespace dwe::game::evolution
