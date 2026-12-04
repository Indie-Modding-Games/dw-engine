#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/item_table.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/death_countdown.hpp>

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

namespace {

using namespace battle_test;
using dwe::screens::NameKeys;

// The species of the battle fixture's fighters, at made-up indices.
dwe::assets::DigimonRow speciesRow(std::string id, std::int32_t index) {
  dwe::assets::DigimonRow row;
  row.id = std::move(id);
  row.index = index;
  return row;
}

dwe::assets::DigimonTable fixtureSpecies() {
  dwe::assets::DigimonTable table;
  table.digimon.push_back(speciesRow("hero", 3));
  table.digimon.push_back(speciesRow("foe", 12));
  return table;
}

dwe::assets::ItemTable fixtureItems() {
  dwe::assets::ItemEntry tonic;
  tonic.id = "tonic";
  tonic.index = 4;
  return dwe::assets::ItemTable{{tonic}};
}

const dwe::screens::ScreenSetting* settingNamed(const dwe::screens::ScreenSettings& settings,
                                                std::string_view name) {
  const auto found = std::ranges::find(settings, name, &dwe::screens::ScreenSetting::name);
  return found == settings.end() ? nullptr : &*found;
}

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

TEST_CASE("the end box lists the drops, the moves learned and what a defeat took") {
  using dwe::screens::EndMessage;
  using dwe::screens::endMessageKey;
  const auto species = fixtureSpecies();
  const auto items = fixtureItems();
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
  const auto items = fixtureItems();
  const dwe::assets::ItemEntry* tonic = items.find("tonic");
  REQUIRE(tonic != nullptr);
  CHECK(names.item(items.handleOf(*tonic)).empty());
  CHECK(dwe::screens::commandLabelKey(Command::Change) == "btl.command_names.0006");
  CHECK(dwe::screens::commandLabelKey(Command::Technique1).empty());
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

TEST_CASE("a folder battle's view shows the target, the orders and the defense bar") {
  const auto species = fixtureSpecies();
  const NameKeys names{&species, nullptr, &testCatalog()};
  Battle classic = startBattle(duel(evenStats(900, 100), evenStats(700, 80)), 3);
  CHECK_FALSE(dwe::screens::battleViewOf(classic, names).folder.has_value());

  BattleSetup setup = duel(evenStats(900, 100), evenStats(700, 80), {"punch", "shot"});
  setup.system = BattleSystemId::Folder;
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
  BattleSetup setup = duel(evenStats(900, 100), evenStats(700, 80), {"punch", "shot"});
  setup.system = BattleSystemId::Folder;
  setup.partner.mp = 0;
  Battle battle = startBattle(std::move(setup), 3);
  auto view = dwe::screens::battleViewOf(battle, names);
  const auto technique = [&](Command command) {
    return std::ranges::find(view.menu, command, &dwe::screens::CommandEntry::command);
  };
  REQUIRE(technique(Command::Technique2) != view.menu.end());
  CHECK(technique(Command::Technique2)->problemKey == "battle.folder.problem.not_enough_mp");
  CHECK(view.folder->noticeKey.empty());

  REQUIRE(battle.order(1, 1));
  REQUIRE(battle.cancelOrders());
  view = dwe::screens::battleViewOf(battle, names);
  CHECK(view.folder->noticeKey == "battle.folder.end.annulled");
  CHECK_FALSE(view.folder->noticeMoveKey.empty());
  CHECK(view.folder->noticeReasonKey.empty());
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
  BattleSetup setup = duel(evenStats(900, 100), evenStats(700, 80), {"punch", "shot"});
  setup.system = BattleSystemId::Folder;
  setup.enemies.push_back(setup.enemies.front());
  setup.enemies.back().position.x = 600;
  Battle battle = startBattle(std::move(setup), 3);
  REQUIRE(battle.order(0, 2));
  REQUIRE(battle.order(0, 2));
  REQUIRE(battle.setStance(Stance::Distance));
  auto view = dwe::screens::battleViewOf(battle, names);
  REQUIRE(view.fighters.size() == 3);
  CHECK(view.fighters[0].tag.empty());
  CHECK(view.fighters[1].tag == "A");
  CHECK(view.fighters[2].tag == "B");
  CHECK(view.fighters[2].id == 2);
  CHECK(view.fighters[2].queued);
  CHECK_FALSE(view.fighters[1].queued);
  CHECK(view.folder->queueTargetTags == std::vector<std::string>{"B", "B"});
  CHECK(view.folder->stance == "distance");

  REQUIRE(battle.order(1, 1));
  view = dwe::screens::battleViewOf(battle, names);
  CHECK(view.folder->noticeKey == "battle.folder.end.replaced");
  CHECK_FALSE(view.folder->noticeByKey.empty());
  CHECK(view.folder->noticeByKey != view.folder->noticeMoveKey);
  CHECK(view.fighters[1].queued);
}
