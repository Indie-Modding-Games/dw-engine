#include <Ruleset.hpp>
#include <SpeciesExtra.hpp>
#include <Traits.hpp>

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "ruleset_fixture.hpp"

namespace dwe::ruleset {

namespace {

using testing::checkSchema;
using testing::errorOf;
using testing::FixturePacks;

constexpr std::string_view TwoTraits = R"(traits:
  - id: light_eater
    until_level: 4
    effects: { food_fill_percent: 30, training_tiredness_percent: -12 }
  - id: sturdy
    effects:
      damage_taken_percent: -20
      low_hp_damage_percent: 30
      low_hp_below_percent: 25
      critical_chance_percent: 10
      status_immunity: [poison, stun]
      mp_cost_percent: -50
      enemy_accuracy_points: -5
)";

Section sectionOf(std::string_view text) {
  auto node = core::parseYaml(text);
  REQUIRE_MESSAGE(node.has_value(), errorOf(node));
  return {.name = std::string{TraitsSection},
          .owner = "test",
          .file = "rules/test/traits.yaml",
          .node = std::move(*node)};
}

// The fixture's `small` ruleset with the traits section and species that have them.
void addTraits(FixturePacks& packs) {
  packs.files.addFile("rules/rules/small/ruleset.yaml", R"(id: small
name: Small
version: 1.0.0
tables:
  digimon: data/digimon
  raise: data/raise
sections: [clock, care, traits, species_extra, all_species]
)");
  packs.files.addFile("rules/rules/small/traits.yaml", std::string{TwoTraits});
  packs.files.addFile("rules/rules/small/species_extra.yaml", R"(species:
  rookie_a:
    trait: light_eater
    level: 3
  champ_a:
    level: 4
)");
  packs.files.addFile("rules/rules/small/all_species.yaml", R"(species:
  champ_a:
    trait: sturdy
  ultimate_a:
    trait: sturdy
)");
}

std::vector<std::string> idsOf(const std::vector<TraitInForce>& traits) {
  std::vector<std::string> ids;
  for (const TraitInForce& held : traits) {
    ids.push_back(held.trait.id + "@" + held.species);
  }
  return ids;
}

} // namespace

TEST_CASE("a traits section reads every effect and follows its schema") {
  checkSchema(TraitsSection, TwoTraits);
  const auto rules = readTraitRules(sectionOf(TwoTraits));
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  REQUIRE(rules->traits.size() == 2);
  const Trait& eater = rules->traits[0];
  CHECK(eater.untilLevel == std::optional<std::int32_t>{4});
  CHECK(eater.effects.foodFillPercent == 30);
  CHECK(eater.effects.trainingTirednessPercent == -12);
  const TraitEffects& sturdy = rules->traits[1].effects;
  CHECK(sturdy.damageTakenPercent == -20);
  CHECK(sturdy.lowHp == std::vector<LowHpRise>{{.belowPercent = 25, .damagePercent = 30}});
  CHECK(sturdy.criticalChancePercent == std::optional<std::int32_t>{10});
  CHECK(sturdy.statusImmunity == StatusImmunity{.poison = true, .stun = true});
  CHECK(sturdy.mpCostPercent == -50);
  CHECK(sturdy.enemyAccuracyPoints == -5);
  CHECK(eater.holdsAt(4));
  CHECK_FALSE(eater.holdsAt(5));
}

TEST_CASE("a traits section refuses unknown effects, lone low HP keys and repeated ids") {
  CHECK_FALSE(readTraitRules(sectionOf("traits: [{id: a, effects: {food: 3}}]")).has_value());
  CHECK_FALSE(readTraitRules(sectionOf("traits: [{id: a, effects: {low_hp_damage_percent: 3}}]"))
                  .has_value());
  CHECK_FALSE(readTraitRules(sectionOf("traits: [{id: a, effects: {status_immunity: [sleep]}}]"))
                  .has_value());
  CHECK_FALSE(readTraitRules(sectionOf("traits: [{id: a, effects: {}}, {id: a, effects: {}}]"))
                  .has_value());
  CHECK_FALSE(
      readTraitRules(sectionOf("traits: [{id: a, until_level: 9, effects: {}}]")).has_value());
}

TEST_CASE("species patches give traits; an all_species entry with only a trait is no fallback") {
  FixturePacks packs;
  addTraits(packs);
  const auto ruleset = loadRuleset(packs.mount(), "small");
  REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
  const auto rules = readTraitRules(*ruleset);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  CHECK(rules->traitOf("rookie_a")->id == "light_eater");
  CHECK(rules->traitOf("champ_a")->id == "sturdy");
  CHECK(rules->traitOf("ultimate_a")->id == "sturdy");
  CHECK(rules->traitOf("baby_a") == nullptr);
  const auto extra = readSpeciesExtra(*ruleset);
  REQUIRE_MESSAGE(extra.has_value(), errorOf(extra));
  CHECK_FALSE(extra->find("ultimate_a")->yields);
  CHECK(extra->find("champ_a")->level == std::optional<std::int32_t>{4});
}

TEST_CASE("a ruleset that extends one with traits keeps them, and without the section has none") {
  FixturePacks packs;
  addTraits(packs);
  packs.files.addFile("rules/rules/child/ruleset.yaml", R"(id: child
name: Child
version: 1.0.0
extends: small
sections: [species_extra]
)");
  packs.files.addFile("rules/rules/child/species_extra.yaml",
                      "species:\n  rookie_a:\n    trait: sturdy\n");
  packs.files.addFile("rules/rules/plain/ruleset.yaml", R"(id: plain
name: Plain
version: 1.0.0
tables:
  digimon: data/digimon
  raise: data/raise
sections: [species_extra]
)");
  packs.files.addFile("rules/rules/plain/species_extra.yaml",
                      "species:\n  rookie_a:\n    trait: nothing\n");
  const auto vfs = packs.mount();
  const auto child = loadRuleset(vfs, "child");
  REQUIRE_MESSAGE(child.has_value(), errorOf(child));
  const auto rules = readTraitRules(*child);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  CHECK(rules->traits.size() == 2);
  CHECK(rules->traitOf("rookie_a")->id == "sturdy");
  const auto plain = loadRuleset(vfs, "plain");
  REQUIRE_MESSAGE(plain.has_value(), errorOf(plain));
  const auto none = readTraitRules(*plain);
  REQUIRE_MESSAGE(none.has_value(), errorOf(none));
  CHECK(none->empty());
  CHECK(none->speciesTraits.empty());
}

TEST_CASE("a species patch naming a trait the section lacks is an error") {
  FixturePacks packs;
  addTraits(packs);
  packs.files.addFile("rules/rules/small/all_species.yaml",
                      "species:\n  ultimate_a:\n    trait: missing\n");
  const auto ruleset = loadRuleset(packs.mount(), "small");
  REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
  CHECK_FALSE(readTraitRules(*ruleset).has_value());
}

TEST_CASE("the traits in force come once each from the forms whose level limit holds") {
  const auto read = readTraitRules(sectionOf(TwoTraits));
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  TraitRules rules = *read;
  rules.speciesTraits = {{"rookie_a", "light_eater"}, {"champ_a", "sturdy"}, {"champ_b", "sturdy"}};
  const std::array<std::string, 4> forms{"baby_a", "rookie_a", "champ_a", "champ_b"};
  CHECK(idsOf(traitsInForce(rules, forms, 4)) ==
        std::vector<std::string>{"light_eater@rookie_a", "sturdy@champ_a"});
  CHECK(idsOf(traitsInForce(rules, forms, 5)) == std::vector<std::string>{"sturdy@champ_a"});
  CHECK(traitsInForce(rules, std::array<std::string, 1>{"baby_a"}, 1).empty());
  CHECK(speciesEffects(rules, "rookie_a", 3).foodFillPercent == 30);
  CHECK(speciesEffects(rules, "rookie_a", 5) == TraitEffects{});
}

TEST_CASE("effects of several traits add up; a percentage rounds to the nearest") {
  Trait first{.id = "a", .effects = {.criticalChancePercent = 5, .meleeDamagePercent = 30}};
  Trait second{.id = "b",
               .effects = {.lowHp = {{.belowPercent = 50, .damagePercent = 10}},
                           .criticalChancePercent = 15,
                           .meleeDamagePercent = 30,
                           .statusImmunity = {.flatten = true}}};
  const std::array<TraitInForce, 2> held{TraitInForce{.trait = first, .species = "x"},
                                         TraitInForce{.trait = second, .species = "y"}};
  const TraitEffects sum = combinedEffects(held);
  CHECK(sum.meleeDamagePercent == 60);
  CHECK(sum.criticalChancePercent == std::optional<std::int32_t>{15});
  CHECK(sum.lowHp.size() == 1);
  CHECK(sum.statusImmunity.flatten);
  CHECK(withPercent(8, -12) == 7);
  CHECK(withPercent(10, 30) == 13);
  CHECK(withPercent(3, -50) == 2);
  CHECK(withPercent(-10, 25) == -13);
}

} // namespace dwe::ruleset
