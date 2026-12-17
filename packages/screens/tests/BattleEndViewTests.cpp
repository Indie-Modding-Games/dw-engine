#include <BattleView.hpp>
#include <ItemTable.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "packages/game/battle/tests/fixture.hpp"
#include "packages/screens/tests/ScreensTestFixture.hpp"

namespace {

using namespace battle_test;
using namespace screens_test;
using dwe::screens::NameKeys;

} // namespace

TEST_CASE("the end box lists the drops, the moves learned and what a defeat took") {
  using dwe::screens::EndMessage;
  using dwe::screens::endMessageKey;
  const auto species = fixtureSpecies();
  const auto items = screens_test::fixtureItems();
  const NameKeys names{&species, &items, &testCatalog()};
  BattleResult result;
  result.outcome = Outcome::Victory;
  result.bits = 120;
  result.drops = {{.item = "tonic", .species = "foe", .position = {}}};
  result.injured = true;
  result.partnerSpecies = "foe";
  dwe::session::BattleAftermath aftermath;
  aftermath.learnedMoves = {"shot"};
  aftermath.statGains[dwe::game::partner::Stat::Offense] = 4;
  aftermath.statsBefore[dwe::game::partner::Stat::Offense] = 80;

  const auto view = dwe::screens::battleEndViewOf(result, aftermath, names);
  CHECK(view.outcomeKey == "battle.outcome.victory");
  CHECK(view.bits == 120);
  REQUIRE(view.lines.size() == 3);
  CHECK(view.lines[0].parts == std::vector<std::string>{"{color:7}", "species.digimon_names.foe",
                                                        endMessageKey(EndMessage::Dropped),
                                                        "main.item_names.0004", "{color:1}{wait}"});
  CHECK(view.lines[1].parts == std::vector<std::string>{"{color:7}", "species.digimon_names.foe",
                                                        endMessageKey(EndMessage::WasInjured)});
  CHECK(view.lines[2].parts == std::vector<std::string>{"{color:7}", "main.move_names.0001",
                                                        endMessageKey(EndMessage::Learned)});
  CHECK(endMessageKey(EndMessage::Dropped) == "btl.battle_effect_messages.0001");
  CHECK(view.statGains.at(2) == 4);
  CHECK(view.stats.at(2) == 80);

  result.outcome = Outcome::Defeat;
  result.drops.clear();
  result.injured = false;
  result.livesLost = 1;
  aftermath.learnedMoves.clear();
  const dwe::assets::ItemEntry* tonic = items.find("tonic");
  REQUIRE(tonic != nullptr);
  aftermath.itemsLost = {{.item = items.handleOf(*tonic), .count = 2}};
  const auto defeat = dwe::screens::battleEndViewOf(result, aftermath, names);
  CHECK(defeat.outcomeKey == "battle.outcome.defeat");
  REQUIRE(defeat.lines.size() == 2);
  CHECK(defeat.lines[0] ==
        dwe::screens::EndLine{
            .parts = {"battle.result.lives_lost"}, .nameKey = {}, .amount = 1, .subjectKey = {}});
  CHECK(defeat.lines[1] == dwe::screens::EndLine{.parts = {"battle.result.item_lost"},
                                                 .nameKey = "main.item_names.0004",
                                                 .amount = 2,
                                                 .subjectKey = {}});
}

TEST_CASE("the end box says the commands the brain opened, then the MP bonus, in two rows") {
  using dwe::screens::EndMessage;
  using dwe::screens::endMessageKey;
  const NameKeys names{nullptr, nullptr, &testCatalog()};
  BattleResult result;
  result.outcome = Outcome::Victory;
  result.commandsLearned = {dwe::game::battle::MenuEntry::Change,
                            dwe::game::battle::MenuEntry::Distance};
  result.mpDiscountLearned = 5;
  const auto view = dwe::screens::battleEndViewOf(result, {}, names);
  REQUIRE(view.lines.size() == 2);
  // Change and Distance share one message, said once.
  CHECK(view.lines[0].parts ==
        std::vector<std::string>{endMessageKey(EndMessage::MoveAwayChangeTarget),
                                 endMessageKey(EndMessage::ListensTo)});
  CHECK(view.lines[1].parts ==
        std::vector<std::string>{endMessageKey(EndMessage::MpConsumptionBonus), "{br}",
                                 endMessageKey(EndMessage::ReducedBy),
                                 "battle.result.mp_bonus_percent"});
  CHECK(view.lines[1].amount == 5);

  const auto settings = dwe::screens::settingsOf(view);
  const auto* parts = settingNamed(settings, "battle.end.0.parts");
  REQUIRE(parts != nullptr);
  CHECK(std::get<std::string>(parts->value) ==
        "btl.battle_effect_messages.0005|btl.battle_effect_messages.0000");
}

TEST_CASE("a disc species named by its number gets its id's key") {
  auto table = fixtureSpecies();
  table.digimon.push_back(speciesRow("player", 0));
  const NameKeys names{&table, nullptr, nullptr};
  CHECK(names.originalSpecies(12) == "species.digimon_names.foe");
  CHECK(names.originalSpecies(13).empty());
  CHECK(names.originalSpecies(-1).empty());
  CHECK(names.playerDefault() == "species.digimon_names.player");
  CHECK(NameKeys{nullptr, nullptr, nullptr}.playerDefault().empty());
}

TEST_CASE("a name whose row is unknown has no key") {
  const NameKeys names{nullptr, nullptr, nullptr};
  CHECK(names.species("hero").empty());
  CHECK(names.move("punch").empty());
  CHECK(names.item(std::string_view{"tonic"}).empty());
  const auto items = screens_test::fixtureItems();
  const dwe::assets::ItemEntry* tonic = items.find("tonic");
  REQUIRE(tonic != nullptr);
  CHECK(names.item(items.handleOf(*tonic)).empty());
  CHECK(dwe::screens::commandLabelKey(Command::Change) == "btl.command_names.0006");
  CHECK(dwe::screens::commandLabelKey(Command::Technique1).empty());
}
