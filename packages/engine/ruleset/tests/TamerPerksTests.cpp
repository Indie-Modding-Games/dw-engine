#include <Ruleset.hpp>
#include <TamerPerks.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "ruleset_fixture.hpp"

namespace dwe::ruleset {

namespace {

using testing::checkSchema;
using testing::errorOf;

constexpr std::string_view Example = R"(levels:
  - { level: 1, move_regen_percent_per_hour: 6 }
  - { level: 3, fishing_line_bonus: 2, battle_bits_percent: 10 }
  - { level: 7, move_regen_percent_per_hour: 12, learn_roll_bonus: 4 }
  - { level: 10, birth_lifetime_hours: 24 }
)";

Section perkSectionOf(std::string_view text) {
  auto node = core::parseYaml(text);
  REQUIRE_MESSAGE(node.has_value(), errorOf(node));
  return {.name = std::string{TamerPerksSection},
          .owner = "test",
          .file = "rules/test/tamer_perks.yaml",
          .node = std::move(*node)};
}

TamerPerkRules readExample() {
  auto rules = readTamerPerkRules(perkSectionOf(Example));
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  return *rules;
}

} // namespace

TEST_CASE("tamer perks: the example passes the schema and reads every level") {
  checkSchema(TamerPerksSection, Example);
  const TamerPerkRules rules = readExample();
  REQUIRE(rules.levels.size() == 4);
  CHECK(rules.levels.front().level == 1);
  CHECK(rules.levels.back().level == 10);
}

TEST_CASE("tamer perks: each knob takes the value of the highest listed level reached") {
  const TamerPerkRules rules = readExample();
  CHECK(rules.at(0) == PerkKnobs{});
  CHECK(rules.at(1) == PerkKnobs{.moveRegenPercentPerHour = 6});
  CHECK(rules.at(6) ==
        PerkKnobs{.moveRegenPercentPerHour = 6, .fishingLineBonus = 2, .battleBitsPercent = 10});
  CHECK(rules.at(7) == PerkKnobs{.moveRegenPercentPerHour = 12,
                                 .fishingLineBonus = 2,
                                 .battleBitsPercent = 10,
                                 .learnRollBonus = 4});
  CHECK(rules.at(10).birthLifetimeHours == 24);
  CHECK(rules.at(10).moveRegenPercentPerHour == 12);
}

TEST_CASE("tamer perks: levels are sorted whatever order they are listed in") {
  auto rules = readTamerPerkRules(perkSectionOf(R"(levels:
  - { level: 5, battle_bits_percent: 20 }
  - { level: 2, battle_bits_percent: 5 }
)"));
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  CHECK(rules->at(4).battleBitsPercent == 5);
  CHECK(rules->at(5).battleBitsPercent == 20);
}

TEST_CASE("tamer perks: unknown perks, levels out of range and repeated levels are errors") {
  CHECK(errorOf(readTamerPerkRules(perkSectionOf("levels: [{level: 1, run_speed: 3}]")))
            .contains("unknown perk 'run_speed'"));
  CHECK(errorOf(readTamerPerkRules(perkSectionOf("levels: [{level: 11, learn_roll_bonus: 3}]")))
            .contains("from 1 to 10"));
  CHECK(errorOf(readTamerPerkRules(perkSectionOf("levels: [{level: 0, learn_roll_bonus: 3}]")))
            .contains("from 1 to 10"));
  CHECK(errorOf(readTamerPerkRules(
                    perkSectionOf("levels: [{level: 2, learn_roll_bonus: 3}, {level: 2}]")))
            .contains("listed twice"));
  CHECK_FALSE(readTamerPerkRules(perkSectionOf("perks: []")).has_value());
}

TEST_CASE("tamer perks: a ruleset reads its section, and one without it has none") {
  testing::FixturePacks packs;
  const auto plain = loadRuleset(packs.mount(), "small");
  REQUIRE_MESSAGE(plain.has_value(), errorOf(plain));
  auto none = readTamerPerkRules(*plain);
  REQUIRE_MESSAGE(none.has_value(), errorOf(none));
  CHECK(none->empty());
  CHECK(none->at(HighestPerkLevel) == PerkKnobs{});

  packs.files.addFile("rules/rules/small/ruleset.yaml", R"(id: small
name: Small
version: 1.0.0
tables:
  digimon: data/digimon
  raise: data/raise
sections: [clock, care, tamer_perks]
)");
  packs.files.addFile("rules/rules/small/tamer_perks.yaml", std::string{Example});
  const auto perked = loadRuleset(packs.mount(), "small");
  REQUIRE_MESSAGE(perked.has_value(), errorOf(perked));
  auto some = readTamerPerkRules(*perked);
  REQUIRE_MESSAGE(some.has_value(), errorOf(some));
  CHECK(some->at(3).fishingLineBonus == 2);
}

} // namespace dwe::ruleset
