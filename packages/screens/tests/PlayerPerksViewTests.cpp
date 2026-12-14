#include <PlayerPerksView.hpp>

#include <doctest/doctest.h>

#include <string>

using dwe::ruleset::PerkLevel;
using dwe::ruleset::TamerPerkRules;
using dwe::screens::perkLine;
using dwe::screens::perkSettings;

TEST_CASE("perks tab: each level lists the knobs it sets, in the knobs' order") {
  TamerPerkRules rules;
  PerkLevel first{.level = 1, .knobs = {}};
  first.knobs[0] = 6;
  first.knobs[3] = 5;
  PerkLevel third{.level = 3, .knobs = {}};
  third.knobs[2] = -10;
  rules.levels = {first, third};
  CHECK(perkLine(rules, 1) == "move_regen_percent_per_hour=6,learn_roll_bonus=5");
  CHECK(perkLine(rules, 2).empty());
  CHECK(perkLine(rules, 3) == "battle_bits_percent=-10");

  const auto settings = perkSettings(rules);
  REQUIRE(settings.size() == 11);
  CHECK(settings[0].name == "player.perks.on");
  CHECK(settings[0].value == dwe::ui::UiValue{true});
  CHECK(settings[3].name == "player.perks.level.3");
  CHECK(settings[3].value == dwe::ui::UiValue{std::string{"battle_bits_percent=-10"}});
}

TEST_CASE("perks tab: a ruleset without the section hides the tab") {
  const auto settings = perkSettings({});
  CHECK(settings[0].value == dwe::ui::UiValue{false});
  CHECK(settings[10].value == dwe::ui::UiValue{std::string{}});
}
