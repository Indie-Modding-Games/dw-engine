#include <BattleView.hpp>
#include <ScreensDeathCountdown.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "packages/game/battle/tests/fixture.hpp"
#include "packages/screens/tests/ScreensTestFixture.hpp"

namespace {

using namespace battle_test;
using namespace screens_test;
using dwe::screens::NameKeys;

} // namespace

TEST_CASE("the battle view names the fighters and shows their bars") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  Battle battle = startBattle(duel(evenStats(900, 100), evenStats(700, 80)), 3);

  const auto view = dwe::screens::battleViewOf(battle, names);
  REQUIRE(view.fighters.size() == 2);
  CHECK(view.fighters[0].nameKey == "species.digimon_names.hero");
  CHECK(view.fighters[0].hp == 900);
  CHECK(view.fighters[0].maxHp == 900);
  CHECK(view.fighters[1].nameKey == "species.digimon_names.foe");
  CHECK(view.fighters[1].maxHp == 700);
  CHECK(view.fighters[1].statusKey.empty());
  CHECK_FALSE(view.reviveSeconds.has_value());
}

TEST_CASE("only the player's side shows a revive countdown, never a fallen enemy") {
  Battle battle = startBattle(duel(evenStats(900, 100), evenStats(700, 80)), 3);
  battle.defeatPartner();
  while (!battle.finished() && !dwe::screens::reviveSecondsOf(battle, PartnerId) &&
         battle.state().frame < 20000) {
    battle.step();
  }
  REQUIRE(dwe::screens::reviveSecondsOf(battle, PartnerId).has_value());
  battle.defeatEnemies();
  while (!battle.finished() && !battle.state().fighters[1].fainted &&
         battle.state().frame < 20000) {
    battle.step();
  }
  REQUIRE(battle.state().fighters[1].fainted);
  CHECK_FALSE(dwe::screens::reviveSecondsOf(battle, 1).has_value());
}

TEST_CASE("a co-op ally's countdown shows while it can get up, and not once it is out") {
  BattleSetup setup = duel(evenStats(400, 100), evenStats(400, 100));
  setup.allies.push_back(
      {.partner = fighterWith("buddy", evenStats(400, 300), {"punch"}, {.x = 300, .z = 0}),
       .condition =
           {.discipline = 50, .tiredness = 0, .sick = false, .injured = false, .knownMoves = {}},
       .tamer = {.x = 300, .z = -800},
       .owner = 1});
  Battle battle = startBattle(std::move(setup), 9);
  const dwe::game::battle::FighterId ally = battle.state().allies.front().id;
  battle.defeatPartner(ally);
  while (!battle.finished() && !dwe::screens::reviveSecondsOf(battle, ally) &&
         battle.state().frame < 20000) {
    battle.step();
  }
  REQUIRE(dwe::screens::reviveSecondsOf(battle, ally).has_value());
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  REQUIRE(dwe::screens::battleViewOf(battle, names).allies.size() == 1);
  CHECK(dwe::screens::battleViewOf(battle, names).allies.front().reviveSeconds > 0);
  while (!battle.finished() && !battle.state().fighters[ally].gone() &&
         battle.state().frame < 20000) {
    battle.step();
  }
  REQUIRE(battle.state().fighters[ally].gone());
  CHECK_FALSE(dwe::screens::reviveSecondsOf(battle, ally).has_value());
  CHECK_FALSE(dwe::screens::battleViewOf(battle, names).allies.front().reviveSeconds.has_value());
}

TEST_CASE("a co-op ally's card names the order it follows now") {
  BattleSetup setup = duel(evenStats(400, 100), evenStats(400, 100));
  setup.allies.push_back(
      {.partner = fighterWith("buddy", evenStats(400, 300), {"punch"}, {.x = 300, .z = 0}),
       .condition =
           {.discipline = 50, .tiredness = 0, .sick = false, .injured = false, .knownMoves = {}},
       .tamer = {.x = 300, .z = -800},
       .owner = 1});
  Battle battle = startBattle(std::move(setup), 9);
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  const dwe::game::battle::FighterId ally = battle.state().allies.front().id;
  const auto view = dwe::screens::battleViewOf(battle, names);
  REQUIRE(view.allies.size() == 1);
  CHECK(view.allies.front().orderKey ==
        dwe::screens::commandLabelOf(battle.state().commandsOf(ally).current,
                                     battle.state().fighters[ally], names));
  CHECK_FALSE(view.allies.front().orderKey.empty());
  CHECK(view.fighters.front().orderKey.empty());
}

TEST_CASE("a player commanding an ally sees its own bag and its own countdown (#418)") {
  BattleSetup setup = duel(evenStats(400, 100), evenStats(400, 100));
  setup.allies.push_back(
      {.partner = fighterWith("buddy", evenStats(400, 300), {"punch"}, {.x = 300, .z = 0}),
       .condition =
           {.discipline = 50, .tiredness = 0, .sick = false, .injured = false, .knownMoves = {}},
       .tamer = {.x = 300, .z = -800},
       .owner = 0});
  Battle battle = startBattle(std::move(setup), 9);
  const dwe::game::battle::FighterId ally = battle.state().allies.front().id;
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  REQUIRE(battle.openBag(ally));
  CHECK(dwe::screens::battleViewOf(battle, names, ally).bagOpen);
  CHECK_FALSE(dwe::screens::battleViewOf(battle, names, PartnerId).bagOpen);
  battle.closeBag(ally);
  battle.defeatPartner(ally);
  while (!battle.finished() && !dwe::screens::deathCountdownTimerOf(battle, ally) &&
         battle.state().frame < 20000) {
    battle.step();
  }
  CHECK(dwe::screens::deathCountdownTimerOf(battle, ally) == std::optional<std::int32_t>{1});
  CHECK_FALSE(dwe::screens::deathCountdownTimerOf(battle).has_value());
}

TEST_CASE("the battle view's menu is the battle's, with the original's command names") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  Battle battle = startBattle(duel(evenStats(900, 100), evenStats(700, 80)), 3);

  const auto view = dwe::screens::battleViewOf(battle, names);
  REQUIRE(view.menu.size() == battle.menu().size());
  for (std::size_t index = 0; index < view.menu.size(); ++index) {
    CHECK(view.menu[index].command == battle.menu()[index]);
  }
  const auto flee =
      std::ranges::find(view.menu, Command::Flee, &dwe::screens::CommandEntry::command);
  REQUIRE(flee != view.menu.end());
  CHECK(flee->labelKey == "btl.command_names.0000");
  const auto yourCall =
      std::ranges::find(view.menu, Command::YourCall, &dwe::screens::CommandEntry::command);
  REQUIRE(yourCall != view.menu.end());
  CHECK(yourCall->labelKey == "btl.command_names.0002");
  CHECK(yourCall->current);
  // Without a full gauge the finisher waits.
  const auto finisher =
      std::ranges::find(view.menu, Command::Finisher, &dwe::screens::CommandEntry::command);
  if (finisher != view.menu.end()) {
    CHECK_FALSE(finisher->available);
  }
  CHECK_FALSE(view.finisher.ready);
}

TEST_CASE("a fight the partner has to win alone shows no commands and no bag (#602)") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  auto setup = duel(evenStats(900, 100), evenStats(700, 80));
  setup.tamerless = true;
  const Battle battle = startBattle(std::move(setup), 3);
  const auto view = dwe::screens::battleViewOf(battle, names);
  CHECK(view.menu.empty());
  CHECK_FALSE(view.bagAvailable);
}

TEST_CASE("a clever partner's menu names its techniques by their moves") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  Battle battle = startBattle(duel(evenStats(900, 600), evenStats(700, 80), {"punch", "shot"}), 3);

  const auto view = dwe::screens::battleViewOf(battle, names);
  const auto first =
      std::ranges::find(view.menu, Command::Technique1, &dwe::screens::CommandEntry::command);
  REQUIRE(first != view.menu.end());
  CHECK(first->labelKey == "main.move_names.0000");
  const auto second =
      std::ranges::find(view.menu, Command::Technique2, &dwe::screens::CommandEntry::command);
  REQUIRE(second != view.menu.end());
  CHECK(second->labelKey == "main.move_names.0001");
}

TEST_CASE("a technique's entry carries the MP it costs the partner now; the others none") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  Battle battle = startBattle(duel(evenStats(900, 600), evenStats(700, 80), {"punch", "shot"}), 3);

  const auto view = dwe::screens::battleViewOf(battle, names);
  const auto shot =
      std::ranges::find(view.menu, Command::Technique2, &dwe::screens::CommandEntry::command);
  REQUIRE(shot != view.menu.end());
  CHECK(shot->mpCost > 0);
  CHECK(shot->mpCost == battle.partnerMoveCost(1));
  const auto flee =
      std::ranges::find(view.menu, Command::Flee, &dwe::screens::CommandEntry::command);
  REQUIRE(flee != view.menu.end());
  CHECK(flee->mpCost == 0);
  const auto settings = dwe::screens::settingsOf(view);
  const auto index = static_cast<std::size_t>(std::distance(view.menu.begin(), shot));
  const auto* cost = settingNamed(settings, std::format("battle.menu.{}.mp_cost", index));
  REQUIRE(cost != nullptr);
  CHECK(std::get<double>(cost->value) == doctest::Approx(shot->mpCost));
}

TEST_CASE(
    "the battle view shows the partner's HP bar always and an enemy's only after damage, and the bag") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  Battle battle = startBattle(duel(evenStats(900, 100), evenStats(700, 80)), 3);

  auto view = dwe::screens::battleViewOf(battle, names);
  CHECK(view.fighters[0].hpBarShown);
  CHECK_FALSE(view.fighters[1].hpBarShown);
  CHECK(view.bagAvailable);
  CHECK_FALSE(view.bagOpen);
  REQUIRE(battle.openBag());
  CHECK(dwe::screens::battleViewOf(battle, names).bagOpen);
  REQUIRE(battle.throwItem({}));
  view = dwe::screens::battleViewOf(battle, names);
  CHECK(view.itemInFlight);
  CHECK_FALSE(view.bagAvailable);
  CHECK_FALSE(view.bagOpen);
  const auto settings = dwe::screens::settingsOf(view);
  const auto* hpBar = settingNamed(settings, "battle.fighter.1.hp_bar");
  REQUIRE(hpBar != nullptr);
  CHECK_FALSE(std::get<bool>(hpBar->value));
  REQUIRE(settingNamed(settings, "battle.item_in_flight") != nullptr);
}

TEST_CASE("the battle view becomes the settings the battle document reads") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  Battle battle = startBattle(duel(evenStats(900, 100), evenStats(700, 80)), 3);

  const auto settings = dwe::screens::settingsOf(dwe::screens::battleViewOf(battle, names));
  const auto* count = settingNamed(settings, "battle.fighter.count");
  REQUIRE(count != nullptr);
  CHECK(std::get<double>(count->value) == doctest::Approx(2.0));
  const auto* name = settingNamed(settings, "battle.fighter.1.name");
  REQUIRE(name != nullptr);
  CHECK(std::get<std::string>(name->value) == "species.digimon_names.foe");
  const auto* revive = settingNamed(settings, "battle.revive_seconds");
  REQUIRE(revive != nullptr);
  CHECK(std::get<double>(revive->value) < 0.0);
  CHECK(settingNamed(settings, "battle.menu.0.label") != nullptr);
}

TEST_CASE("std_main.c STD_renderFighterCounter: a tournament match shows its clock, others none") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  Battle plain = startBattle(duel(evenStats(900, 100), evenStats(700, 80)), 3);
  const auto none = dwe::screens::battleViewOf(plain, names);
  CHECK_FALSE(none.matchSeconds.has_value());
  const dwe::screens::ScreenSettings noClock = dwe::screens::settingsOf(none);
  const auto* hidden = settingNamed(noClock, dwe::screens::MatchSecondsSetting);
  REQUIRE(hidden != nullptr);
  CHECK(std::get<double>(hidden->value) < 0.0);

  BattleSetup setup = duel(evenStats(900, 100), evenStats(700, 80));
  setup.kind = BattleKind::Tournament;
  setup.scripted = true;
  setup.timeLimit = 99;
  Battle match = startBattle(std::move(setup), 3);
  CHECK(dwe::screens::battleViewOf(match, names).matchSeconds == 99);
  // STD_tickFighterCounter: one second every 20 frames.
  while (match.state().matchClock && match.state().matchClock->seconds == 99 && !match.finished()) {
    match.step();
  }
  const auto view = dwe::screens::battleViewOf(match, names);
  CHECK(view.matchSeconds == 98);
  const dwe::screens::ScreenSettings clock = dwe::screens::settingsOf(view);
  const auto* shown = settingNamed(clock, dwe::screens::MatchSecondsSetting);
  REQUIRE(shown != nullptr);
  CHECK(std::get<double>(shown->value) == 98.0);
}

TEST_CASE("the battle view shows the field's weather and the specialties it favours") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  BattleSetup setup = duel(evenStats(900, 100), evenStats(700, 80));
  setup.weather = {.kind = "storm", .specialtyPercent = {-20, 0, 20}};
  const Battle battle = startBattle(std::move(setup), 3);
  const auto view = dwe::screens::battleViewOf(battle, names);
  CHECK(view.weather.kind == "storm");
  CHECK(view.weather.upKeys == std::vector<std::string>{"battle.specialty.2"});
  CHECK(view.weather.downKeys == std::vector<std::string>{"battle.specialty.0"});
  const auto settings = dwe::screens::settingsOf(view);
  const auto* kind = valueNamed(settings, "battle.weather.kind");
  REQUIRE(kind != nullptr);
  CHECK(std::get<std::string>(*kind) == "storm");
  const auto* ups = valueNamed(settings, "battle.weather.up.count");
  REQUIRE(ups != nullptr);
  CHECK(std::get<double>(*ups) == 1.0);
  CHECK(valueNamed(settings, "battle.weather.down.0.name") != nullptr);

  const Battle clear = startBattle(duel(evenStats(900, 100), evenStats(700, 80)), 3);
  CHECK(dwe::screens::battleViewOf(clear, names).weather == dwe::screens::BattleView::Weather{});
}
