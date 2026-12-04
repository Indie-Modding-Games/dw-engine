// A guest's battle HUD reads as the host's: orders, gauge, plates, HP bars, status, strip and end
// box.

#include <dwe/game/battle/text_keys.hpp>

#include <doctest/doctest.h>

#include "GuestBattleSide.hpp"
#include "GuestBattleUi.hpp"
#include "coop/battles/GuestBattleDocument.hpp"

using namespace dwe::app::test::guest_battle;

TEST_CASE("a guest's battle HUD names the partners' orders and fills its finisher gauge") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  static_cast<void>(battle.command(dwe::game::battle::Command::Technique2));
  for (int step = 0; step < 90; ++step) {
    battle.step();
  }
  GuestSide guest;
  guest.begin(beginOf(battle));
  const BattleView host = dwe::screens::battleViewOf(battle, names, ally);
  const BattleView seen = guest.see(battle, ally, names);
  REQUIRE(host.allies.size() == 1);
  CHECK_FALSE(host.allies.front().orderKey.empty());
  checkSameOrders(seen, host);
  checkSameGauge(seen, host);
  CHECK_FALSE(seen.folder.has_value());
}

TEST_CASE("a guest's battle HUD shows its partner's Folder plate as the host reads it") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Folder);
  const FighterId ally = battle.state().allies.front().id;
  REQUIRE(battle.order(1, 1, ally));
  REQUIRE(battle.order(0, 1, ally));
  REQUIRE(battle.order(1, 1, ally));
  REQUIRE(battle.order(0, 1));
  for (int step = 0; step < 12; ++step) {
    battle.step();
  }
  GuestSide guest;
  guest.begin(beginOf(battle));
  BattleView host = dwe::screens::battleViewOf(battle, names, ally);
  BattleView seen = guest.see(battle, ally, names);
  REQUIRE(host.folder.has_value());
  CHECK(!host.folder->moveKey.empty());
  CHECK_FALSE(host.folder->queue.empty());
  CHECK(seen.folder == host.folder);
  const dwe::screens::ScreenSettings settings = dwe::screens::settingsOf(seen);
  CHECK(std::ranges::any_of(settings, [](const dwe::screens::ScreenSetting& setting) {
    const auto* on = std::get_if<bool>(&setting.value);
    return setting.name == dwe::screens::FolderActiveSetting && on != nullptr && *on;
  }));
  REQUIRE(seen.fighters.size() == host.fighters.size());
  for (std::size_t index = 0; index < host.fighters.size(); ++index) {
    CHECK(seen.fighters[index].targeted == host.fighters[index].targeted);
    CHECK(seen.fighters[index].queued == host.fighters[index].queued);
  }
  checkSameOrders(seen, host);
  checkSameGauge(seen, host);

  REQUIRE(battle.cancelOrders(ally));
  REQUIRE(battle.setStance(dwe::game::battle::Stance::Guard));
  host = dwe::screens::battleViewOf(battle, names, ally);
  seen = guest.see(battle, ally, names);
  CHECK_FALSE(host.folder->noticeKey.empty());
  CHECK(seen.folder == host.folder);
  checkSameOrders(seen, host);
}

TEST_CASE("a guest's battle HUD shows each foe's HP bar only when the host's shows it") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  GuestSide guest;
  guest.begin(beginOf(battle));
  const auto checkSameBars = [&] {
    const BattleView host = dwe::screens::battleViewOf(battle, names, ally);
    const BattleView seen = guest.see(battle, ally, names);
    REQUIRE(seen.fighters.size() == host.fighters.size());
    for (std::size_t index = 0; index < host.fighters.size(); ++index) {
      CHECK(seen.fighters[index].hpBarShown == host.fighters[index].hpBarShown);
    }
    return host.fighters.back().hpBarShown;
  };
  CHECK_FALSE(checkSameBars());
  bool hit = false;
  while (!battle.finished() && battle.state().frame < 20000 && !hit) {
    const dwe::game::battle::BattleEvents& events = battle.step();
    hit = std::ranges::any_of(events, [](const dwe::game::battle::BattleEvent& event) {
      return event.kind == dwe::game::battle::EventKind::AttackHit && event.fighter == 1;
    });
  }
  REQUIRE(hit);
  CHECK(checkSameBars());
}

TEST_CASE("a guest's battle HUD shows from the host's intro and leaves the end box to its own") {
  CHECK(dwe::app::coopHudPhaseOf(coop::BattlePhase::Intro) == dwe::app::IntroPhase);
  CHECK(dwe::app::coopHudPhaseOf(coop::BattlePhase::Fight) == dwe::app::FightPhase);
  CHECK(dwe::app::coopHudPhaseOf(coop::BattlePhase::Victory) == dwe::app::VictoryPhase);
  CHECK_FALSE(dwe::app::coopHudPhaseOf(coop::BattlePhase::End).has_value());
  CHECK_FALSE(dwe::app::coopHudPhaseOf(coop::BattlePhase::Closing).has_value());
}

TEST_CASE("a guest's ally rows name each partner's status as the host's rows do") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  Battle battle = allyBattle(BattleSystemId::Classic);
  const FighterId ally = battle.state().allies.front().id;
  GuestSide guest;
  guest.begin(beginOf(battle));
  BattleView seen = guest.see(battle, ally, names);
  REQUIRE(seen.allies.size() == 1);
  CHECK(seen.allies.front().statusKey.empty());

  seen = guest.see(battle, ally, names, std::nullopt, [](coop::BattleFrame& frame) {
    frame.fighters.at(dwe::game::battle::PartnerId).status =
        static_cast<std::uint8_t>(dwe::game::battle::StatusEffect::Stun);
  });
  CHECK(seen.allies.front().statusKey ==
        dwe::game::battle::statusTextKey(dwe::game::battle::StatusEffect::Stun));
  const coop::BattleFrame sent = dwe::app::coopBattleFrameOf(battle, ally);
  for (std::size_t index = 0; index < sent.fighters.size(); ++index) {
    CHECK(sent.fighters[index].status == static_cast<std::uint8_t>(dwe::screens::shownStatusOf(
                                             battle.state().fighters.at(index).status)));
  }
}

TEST_CASE("a guest's end box says how the battle ended and whom it waits on") {
  CHECK(dwe::app::coopOutcomeName(std::nullopt).empty());
  CHECK(dwe::app::coopOutcomeName(coop::BattleOutcome::Victory) == "victory");
  CHECK(dwe::app::coopOutcomeName(coop::BattleOutcome::Fled) == "fled");
  CHECK(dwe::app::coopOutcomeName(coop::BattleOutcome::Defeat) == "defeat");

  BattleUi screen;
  auto asset = dwe::assets::AssetId::parse("ui/coop_battle/document");
  REQUIRE(asset.has_value());
  REQUIRE(screen.ui->loadDocument(dwe::app::CoopBattleDocument, *asset).has_value());
  const auto showEnd = [&](std::string_view role, std::string_view outcome, bool waiting) {
    dwe::screens::publish(*screen.ui,
                          {{.name = "coop_battle.shown", .value = true},
                           {.name = "coop_battle.role", .value = std::string{role}},
                           {.name = "coop_battle.phase", .value = std::string{"end"}},
                           {.name = "coop_battle.outcome", .value = std::string{outcome}},
                           {.name = "coop_battle.waiting", .value = waiting},
                           {.name = "coop_battle.starter.name", .value = std::string{"Rivarux"}}},
                          dwe::app::CoopBattleRevisionSetting);
    screen.ui->show(dwe::app::CoopBattleDocument, true);
    screen.frames(2);
  };
  const auto text = [&](std::string_view element) {
    return screen.ui->elementText(dwe::app::CoopBattleDocument, element);
  };
  showEnd("helper", "defeat", true);
  CHECK(text("title") == screen.texts->text("coop_battle.outcome_defeat"));
  CHECK(text("title") != screen.texts->text("coop_battle.title_helper"));
  CHECK(text("phase").find("Rivarux") != std::string::npos);
  CHECK_FALSE(screen.ui->elementShown(dwe::app::CoopBattleDocument, "close"));

  showEnd("ally", "victory", true);
  CHECK(text("title") == screen.texts->text("coop_battle.outcome_victory"));

  showEnd("starter", "defeat", false);
  CHECK(text("title") == screen.texts->text("coop_battle.outcome_defeat"));
  CHECK(screen.ui->elementShown(dwe::app::CoopBattleDocument, "close"));
}

TEST_CASE("a guest's strip names its partner's techniques and finisher as the host's does") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  for (const BattleSystemId system : {BattleSystemId::Classic, BattleSystemId::Folder}) {
    CAPTURE(static_cast<int>(system));
    Battle battle = allyBattle(system);
    const FighterId ally = battle.state().allies.front().id;
    GuestSide guest;
    guest.begin(beginOf(battle));
    const BattleView host = dwe::screens::battleViewOf(battle, names, ally);
    const BattleView seen = guest.see(battle, ally, names);
    REQUIRE(seen.menu.size() == host.menu.size());
    CHECK(std::ranges::any_of(host.menu, [](const dwe::screens::CommandEntry& entry) {
      return entry.command == dwe::game::battle::Command::Finisher;
    }));
    for (std::size_t index = 0; index < host.menu.size(); ++index) {
      CAPTURE(index);
      CHECK(seen.menu[index].labelKey == host.menu[index].labelKey);
    }
  }
}

TEST_CASE("a guest's strip stays the host's while its partner lies fallen") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  BattleSetup setup =
      battle_test::duel(battle_test::evenStats(900, 100), battle_test::evenStats(700, 400),
                        {"punch", "shot", "", "big_finish"});
  setup.system = BattleSystemId::Folder;
  setup.allies.push_back(
      {.partner = battle_test::fighterWith("buddy", battle_test::evenStats(800, 10),
                                           {"punch", "shot", "", "big_finish"}, {.x = 0, .z = 400}),
       .condition =
           {.discipline = 50, .tiredness = 0, .sick = false, .injured = false, .knownMoves = {}},
       .tamer = {.x = 300, .z = -800},
       .owner = Guest});
  setup.allies.back().partner.hp = 1;
  Battle battle = battle_test::startBattle(std::move(setup), 9);
  const FighterId ally = battle.state().allies.front().id;
  for (int step = 0; step < 6000 && !battle.state().fighters[ally].fainted; ++step) {
    battle.step();
  }
  REQUIRE(battle.state().fighters[ally].fainted);
  GuestSide guest;
  guest.begin(beginOf(battle));
  const BattleView host = dwe::screens::battleViewOf(battle, names, ally);
  const BattleView seen = guest.see(battle, ally, names);
  REQUIRE(host.folder.has_value());
  REQUIRE(seen.folder.has_value());
  CHECK_FALSE(host.folder->targetKey.empty());
  CHECK(seen.folder == host.folder);
  REQUIRE(seen.menu.size() == host.menu.size());
  for (std::size_t index = 0; index < host.menu.size(); ++index) {
    CAPTURE(index);
    CHECK(seen.menu[index].labelKey == host.menu[index].labelKey);
  }
}
