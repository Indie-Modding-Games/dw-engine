// Species traits on care (apps/docs/architecture/rulesets.md, «Traits»): which traits are in
// force, and one test per care hook.
#include <Partner.hpp>
#include <PartnerStateYaml.hpp>
#include <Traits.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "partner_fixture.hpp"

namespace dwe::game::partner {

namespace {

using testing::OriginalRuleset;
using testing::Raising;

// The rules with one trait for the test rookie (line_mid) and others for the forms named.
PartnerRules withTraits(const ruleset::TraitEffects& effects, std::vector<ruleset::Trait> more = {},
                        std::vector<std::pair<std::string, std::string>> species = {}) {
  OriginalRuleset original;
  PartnerRules rules = original.rules();
  rules.traits.traits.push_back({.id = "tested", .effects = effects});
  rules.traits.speciesTraits.insert_or_assign("line_mid", "tested");
  for (ruleset::Trait& trait : more) {
    rules.traits.traits.push_back(std::move(trait));
  }
  for (auto& [form, trait] : species) {
    rules.traits.speciesTraits.insert_or_assign(form, trait);
  }
  return rules;
}

std::vector<std::string> traitIds(const Partner& partner) {
  std::vector<std::string> ids;
  for (const ruleset::TraitInForce& held : partner.traits().held) {
    ids.push_back(held.trait.id + "@" + held.species);
  }
  return ids;
}

void traitEvolve(Raising& raising, std::string_view species) {
  auto changed = raising.partner().lineage().changeSpecies(species, raising.clock());
  REQUIRE_MESSAGE(changed.has_value(), testing::errorOf(changed));
}

std::int32_t tirednessOfTraining(Raising& raising) {
  const std::int32_t before = raising.state().mood.tiredness;
  auto result = raising.partner().activities().train({.place = "trn",
                                                      .course = "hp",
                                                      .slotTenths = 0,
                                                      .gymUpgraded = false,
                                                      .hasTrainingManual = false},
                                                     raising.clock());
  REQUIRE_MESSAGE(result.has_value(), testing::errorOf(result));
  return raising.state().mood.tiredness - before;
}

} // namespace

TEST_CASE("traits: the forms of the current life give theirs while their level limit holds") {
  PartnerRules rules = withTraits(
      {}, {{.id = "young", .untilLevel = 3, .effects = {}}, {.id = "big", .effects = {}}},
      {{"line_small", "young"}, {"line_big", "big"}});
  Raising raising(std::move(rules), "line_small");
  CHECK(traitIds(raising.partner()) == std::vector<std::string>{"young@line_small"});
  traitEvolve(raising, "line_mid");
  CHECK(traitIds(raising.partner()) ==
        std::vector<std::string>{"young@line_small", "tested@line_mid"});
  traitEvolve(raising, "line_big");
  CHECK(traitIds(raising.partner()) == std::vector<std::string>{"tested@line_mid", "big@line_big"});
  traitEvolve(raising, "line_mid");
  CHECK(traitIds(raising.partner()) ==
        std::vector<std::string>{"young@line_small", "tested@line_mid"});
}

TEST_CASE("traits: a new egg starts with none of the last life's") {
  Raising raising(withTraits({}, {}, {{"line_big", "tested"}}), "line_mid");
  testing::dieNaturally(raising);
  auto reborn = raising.partner().lineage().rebirth(raising.clock(), 0, 0);
  REQUIRE_MESSAGE(reborn.has_value(), testing::errorOf(reborn));
  CHECK(raising.partner().traits().held.empty());
}

TEST_CASE(
    "traits: an old save with no lineage has none of the earlier forms; one with it has them") {
  Raising raising(withTraits({}, {{.id = "young", .effects = {}}}, {{"line_small", "young"}}),
                  "line_small");
  traitEvolve(raising, "line_big");
  PartnerState saved = raising.partner().lineage().savedState();
  PartnerState old = saved;
  old.lineage.clear();
  for (const PartnerState& state : {old, saved}) {
    auto read = fromYaml(toYaml(state));
    REQUIRE_MESSAGE(read.has_value(), testing::errorOf(read));
    auto restored = raising.partner().lineage().restore(std::move(*read));
    REQUIRE_MESSAGE(restored.has_value(), testing::errorOf(restored));
    CHECK(raising.partner().traits().held.size() == (state.lineage.empty() ? 0U : 1U));
  }
}

TEST_CASE("traits: food_fill_percent changes how much food fills") {
  Raising plain(withTraits({}), "line_mid");
  Raising light(withTraits({.foodFillPercent = 30}), "line_mid");
  for (Raising* raising : {&plain, &light}) {
    raising->edit([](PartnerState& state) { state.hunger.energy = 0; });
    FoodEffect food;
    food.meal = false;
    food.energy = 10;
    raising->partner().hunger().eat(food, raising->clock());
  }
  CHECK(plain.state().hunger.energy == 10);
  CHECK(light.state().hunger.energy == 13);
}

TEST_CASE("traits: training_tiredness_percent rounds to the nearest") {
  Raising plain(withTraits({}), "line_mid");
  Raising easy(withTraits({.trainingTirednessPercent = -12}), "line_mid");
  const std::int32_t base = tirednessOfTraining(plain);
  CHECK(tirednessOfTraining(easy) == ruleset::withPercent(base, -12));
}

TEST_CASE("traits: sickness_chance_percent changes the hourly roll and spoiled food") {
  Raising raising(withTraits({.sicknessChancePercent = -100}), "line_mid");
  FoodEffect spoiled;
  spoiled.meal = false;
  spoiled.sicknessPercent = 100;
  raising.partner().hunger().eat(spoiled, raising.clock());
  CHECK_FALSE(raising.state().conditions.has(Condition::Sick));
  PartnerState state = raising.state();
  state.health.sicknessTries = 40;
  ruleset::Random random{1};
  const PartnerRules& rules = raising.rules();
  CHECK(rules.strategies.sicknessRoll->fallsSick(state, rules.care, 0, random));
  CHECK_FALSE(rules.strategies.sicknessRoll->fallsSick(state, rules.care, -100, random));
}

TEST_CASE("traits: sleep_later_hours puts it to sleep later and wakes it at the same hour") {
  Raising plain(withTraits({}), "line_mid");
  Raising late(withTraits({.sleepLaterHours = 2}), "line_mid");
  const SleepState& before = plain.state().sleep;
  const SleepState& after = late.state().sleep;
  CHECK(after.sleepyHour == (before.sleepyHour + 2) % 24);
  CHECK(after.wakeHour == before.wakeHour);
  CHECK(after.asleepHours == before.asleepHours - 2);
  CHECK(after.awakeHours == before.awakeHours + 2);
}

TEST_CASE("traits: toilet_interval_percent makes the need come slower") {
  Raising slow(withTraits({.toiletIntervalPercent = 50}), "line_mid");
  CHECK(slow.state().toilet.poopLevel == 27);
}

TEST_CASE("traits: happiness_loss_percent scales what care events take away") {
  Raising raising(withTraits({.happinessLossPercent = -50}), "line_mid");
  raising.partner().mood().scold();
  CHECK(raising.state().mood.happiness == 45);
}

} // namespace dwe::game::partner
