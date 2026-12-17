#include <doctest/doctest.h>

#include <string>
#include <utility>

#include "../fixture.hpp"

using namespace battle_test;

namespace {

BattleRules wildRules() {
  BattleRules rules = originalRules();
  rules.extras.wildEvolution.on = true;
  rules.extras.wildEvolution.rollHpPercent = 95;
  rules.extras.wildEvolution.chance = 100;
  rules.extras.wildEvolution.chanceFar = 100;
  rules.extras.wildEvolution.lowHpChance = 0;
  return rules;
}

BattleSetup wildEvolutionDuel() {
  BattleSetup setup = duel(evenStats(3000, 200), evenStats(600, 40));
  setup.partner.level = 4;
  Combatant form = fighterWith("foe_champion", evenStats(900, 60), {"punch"}, {.x = 0, .z = 600});
  form.level = 4;
  setup.wildForms = {std::move(form)};
  return setup;
}

} // namespace

TEST_CASE("a weaker wild enemy evolves once its HP first drops when the roll allows it") {
  const BattleRules rules = wildRules();
  Battle battle = startBattle(wildEvolutionDuel(), 7, rules);
  const BattleEvents events = runToEnd(battle);
  CHECK(hasEvent(events, EventKind::WildEvolved));
  REQUIRE(battle.state().wildEvolution.has_value());
  CHECK(battle.state().wildEvolution->evolved ==
        std::pair<std::string, std::string>{"foe", "foe_champion"});
}

TEST_CASE("without forms from the session a wild battle never evolves its enemy") {
  BattleSetup setup = wildEvolutionDuel();
  setup.wildForms.clear();
  const BattleRules rules = wildRules();
  Battle battle = startBattle(std::move(setup), 7, rules);
  CHECK_FALSE(hasEvent(runToEnd(battle), EventKind::WildEvolved));
}
