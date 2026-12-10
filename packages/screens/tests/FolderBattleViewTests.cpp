#include <BattleView.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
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

// The fixture's duel in the Folder battle, the partner with a punch and a shot.
BattleSetup folderDuel() {
  BattleSetup setup = duel(evenStats(900, 100), evenStats(700, 80), {"punch", "shot"});
  setup.system = BattleSystemId::Folder;
  return setup;
}

} // namespace

TEST_CASE("a folder battle's view shows the target, the orders and the defense bar") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  Battle classic = startBattle(duel(evenStats(900, 100), evenStats(700, 80)), 3);
  CHECK_FALSE(dwe::screens::battleViewOf(classic, names).folder.has_value());

  BattleSetup setup = folderDuel();
  Battle battle = startBattle(std::move(setup), 3);
  REQUIRE(battle.order(1, 1));
  REQUIRE(battle.order(0, 1));
  const auto view = dwe::screens::battleViewOf(battle, names);
  REQUIRE(view.folder.has_value());
  CHECK(view.folder->targetKey == "species.digimon_names.foe");
  CHECK(view.folder->queue.size() == 2);
  CHECK(view.folder->queueTargets ==
        std::vector<std::string>{"species.digimon_names.foe", "species.digimon_names.foe"});
  CHECK(view.folder->barMax > 0);
  const auto settings = dwe::screens::settingsOf(view);
  const auto* target = settingNamed(settings, dwe::screens::FolderTargetSetting);
  REQUIRE(target != nullptr);
  CHECK(std::get<std::string>(target->value) == "species.digimon_names.foe");
}

TEST_CASE("a folder battle's view says why a move cannot be ordered and how an order ended") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  BattleSetup setup = folderDuel();
  setup.partner.mp = 0;
  Battle battle = startBattle(std::move(setup), 3);
  auto view = dwe::screens::battleViewOf(battle, names);
  const auto technique = [&](Command command) {
    return std::ranges::find(view.menu, command, &dwe::screens::CommandEntry::command);
  };
  REQUIRE(technique(Command::Technique2) != view.menu.end());
  CHECK(technique(Command::Technique2)->problemKey == "battle.folder.problem.not_enough_mp");
  CHECK(view.folder->notice.key.empty());

  REQUIRE(battle.order(1, 1));
  REQUIRE(battle.cancelOrders());
  view = dwe::screens::battleViewOf(battle, names);
  CHECK(view.folder->notice.key == "battle.folder.end.annulled");
  CHECK_FALSE(view.folder->notice.moveKey.empty());
  CHECK(view.folder->notice.reasonKey.empty());
  const auto settings = dwe::screens::settingsOf(view);
  const auto* notice = settingNamed(settings, dwe::screens::FolderNoticeSetting);
  REQUIRE(notice != nullptr);
  CHECK(std::get<std::string>(notice->value) == "battle.folder.end.annulled");
}

TEST_CASE("a folder battle's technique entries carry their area and friendly fire") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  BattleSetup setup = duel(evenStats(900, 600), evenStats(700, 80), {"wide_blast", "shot"});
  const auto entryOf = [](const dwe::screens::BattleView& view, Command command) {
    return std::ranges::find(view.menu, command, &dwe::screens::CommandEntry::command);
  };
  const auto classic = dwe::screens::battleViewOf(startBattle(setup, 3), names);
  REQUIRE(entryOf(classic, Command::Technique1) != classic.menu.end());
  CHECK(entryOf(classic, Command::Technique1)->area.empty());

  setup.system = BattleSystemId::Folder;
  const auto view = dwe::screens::battleViewOf(startBattle(std::move(setup), 3), names);
  const auto blast = entryOf(view, Command::Technique1);
  const auto shot = entryOf(view, Command::Technique2);
  REQUIRE(blast != view.menu.end());
  REQUIRE(shot != view.menu.end());
  CHECK(blast->area == "around_self");
  CHECK(blast->friendlyFire);
  CHECK(shot->area.empty());
  CHECK_FALSE(shot->friendlyFire);
  const auto settings = dwe::screens::settingsOf(view);
  const auto index = static_cast<std::size_t>(std::distance(view.menu.begin(), blast));
  const auto* area = settingNamed(settings, std::format("battle.menu.{}.area", index));
  const auto* friendly = settingNamed(settings, std::format("battle.menu.{}.friendly_fire", index));
  REQUIRE(area != nullptr);
  REQUIRE(friendly != nullptr);
  CHECK(std::get<std::string>(area->value) == "around_self");
  CHECK(std::get<bool>(friendly->value));
}

TEST_CASE(
    "a folder battle's view letters twin foes, marks the aimed ones and names a replacement") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  BattleSetup setup = folderDuel();
  setup.enemies.push_back(setup.enemies.front());
  setup.enemies.back().position.x = 600;
  Battle battle = startBattle(std::move(setup), 3);
  REQUIRE(battle.order(0, 2));
  REQUIRE(battle.order(0, 2));
  REQUIRE(battle.setStance(Stance::Distance));
  auto view = dwe::screens::battleViewOf(battle, names);
  REQUIRE(view.fighters.size() == 3);
  const std::vector<std::string> tags{view.fighters[0].tag, view.fighters[1].tag,
                                      view.fighters[2].tag};
  CHECK(tags == std::vector<std::string>{"", "A", "B"});
  CHECK(view.fighters[2].id == 2);
  CHECK(view.fighters[2].queued);
  CHECK_FALSE(view.fighters[1].queued);
  CHECK(view.folder->queueTargetTags == std::vector<std::string>{"B", "B"});
  CHECK(view.folder->stance == "distance");

  REQUIRE(battle.order(1, 1));
  view = dwe::screens::battleViewOf(battle, names);
  CHECK(view.folder->notice.key == "battle.folder.end.replaced");
  CHECK_FALSE(view.folder->notice.byKey.empty());
  CHECK(view.folder->notice.byKey != view.folder->notice.moveKey);
  CHECK(view.fighters[1].queued);
}
