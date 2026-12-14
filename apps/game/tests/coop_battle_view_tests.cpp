#include <CoopProtocol.hpp>
#include <FieldNpcs.hpp>
#include <SceneWorld.hpp>
#include <SessionSound.hpp>

#include <doctest/doctest.h>
#include <glm/vec2.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "NpcRowSupport.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "packages/game/field/tests/fixture.hpp"

namespace coop = dwe::game::coop;
using dwe::app::coopBattleSoundsOf;
using dwe::app::coopFightCentre;
using dwe::app::coopFollowFight;
using dwe::app::CoopThrowFollower;
using dwe::app::CoopThrowPurse;

namespace {

coop::BattleBegin fourPlayers() {
  return {.battle = 1,
          .starter = 2,
          .ask = 5,
          .mapId = "m",
          .enemyNpcs = {4, 7},
          .species = {"gabumon", "kunemon", "betamon", "agumon", "palmon"},
          .fixedFight = false,
          .allies = {coop::HostPlayerId, 3}};
}

coop::BattleThrow thrown(std::uint16_t serial, coop::PlayerId thrower, coop::BattleThrowStage stage,
                         std::uint8_t target = 0) {
  return {.serial = serial,
          .thrower = thrower,
          .item = "meat",
          .stage = stage,
          .x = 0,
          .z = 0,
          .height = 0,
          .target = target};
}

} // namespace

TEST_CASE("a guest plays every body of the host's battle from its own species' bank") {
  using dwe::session::FirstAllySoundSlot;
  const auto sounds = coopBattleSoundsOf(fourPlayers(), 3);
  CHECK(sounds.enemies == std::vector<std::string>{"kunemon", "betamon"});
  CHECK(sounds.partners == std::vector<std::string>{"gabumon", "agumon"});
  CHECK(sounds.slotOf(4) == 5);
  CHECK(sounds.slotOf(7) == 6);
  CHECK(sounds.slotOf(coop::PartnerFigureSlot) == FirstAllySoundSlot);
  CHECK(sounds.slotOf(coop::allyFigureSlot(coop::HostPlayerId)) == FirstAllySoundSlot + 1);
  CHECK(sounds.slotOf(coop::allyFigureSlot(3)) == 4);
  const auto starter = coopBattleSoundsOf(fourPlayers(), 2);
  CHECK(starter.partners == std::vector<std::string>{"agumon", "palmon"});
  CHECK(starter.slotOf(coop::PartnerFigureSlot) == 4);
  CHECK(starter.slotOf(coop::allyFigureSlot(3)) == FirstAllySoundSlot + 1);
  const auto helper = coopBattleSoundsOf(fourPlayers(), 1);
  CHECK(helper.partners.size() == 3);
  CHECK(helper.slotOf(coop::allyFigureSlot(3)) == FirstAllySoundSlot + 2);
}

TEST_CASE("a guest starts each throw's clip once and shows each landing's glow once") {
  CoopThrowFollower follower;
  auto step = follower.follow(std::vector{thrown(1, 0, coop::BattleThrowStage::Hand)});
  CHECK(step.started == std::vector<coop::PlayerId>{0});
  REQUIRE(step.shown.size() == 1);
  CHECK(step.shown.front().serial == 1);
  CHECK(step.landed.empty());
  step = follower.follow(std::vector{thrown(1, 0, coop::BattleThrowStage::Flight)});
  CHECK(step.started.empty());
  CHECK(step.shown.size() == 1);
  step = follower.follow(std::vector{thrown(1, 0, coop::BattleThrowStage::Flight)});
  CHECK(step.started.empty());
  step = follower.follow(std::vector{thrown(1, 0, coop::BattleThrowStage::Landed, 4),
                                     thrown(2, 2, coop::BattleThrowStage::Hand)});
  REQUIRE(step.landed.size() == 1);
  CHECK(step.landed.front().target == 4);
  CHECK(step.started == std::vector<coop::PlayerId>{2});
  REQUIRE(step.shown.size() == 1);
  CHECK(step.shown.front().serial == 2);
  step = follower.follow(std::vector{thrown(1, 0, coop::BattleThrowStage::Landed, 4),
                                     thrown(1, 0, coop::BattleThrowStage::Flight)});
  CHECK(step.landed.empty());
  CHECK(step.shown.empty());
  step = follower.follow(std::vector{thrown(3, 1, coop::BattleThrowStage::Landed, 0)});
  CHECK(step.started.empty());
  CHECK(step.landed.size() == 1);
  follower.reset();
  step = follower.follow(std::vector{thrown(1, 0, coop::BattleThrowStage::Hand)});
  CHECK(step.started.size() == 1);
}

TEST_CASE("a guest shows every item thrown at the same time, not just the last") {
  CoopThrowFollower follower;
  const auto step = follower.follow(std::vector{thrown(1, 0, coop::BattleThrowStage::Hand),
                                                thrown(2, 2, coop::BattleThrowStage::Flight),
                                                thrown(3, 1, coop::BattleThrowStage::Landed, 4)});
  CHECK(step.started == std::vector<coop::PlayerId>{0, 2});
  REQUIRE(step.shown.size() == 2);
  CHECK(step.shown.at(0).serial == 1);
  CHECK(step.shown.at(1).serial == 2);
  CHECK(step.landed.size() == 1);
}

TEST_CASE("a guest pays for its thrown item only once the host's frames show the throw") {
  CoopThrowPurse purse;
  const coop::PlayerId self = 2;
  REQUIRE(purse.canAsk());
  purse.asked(10);
  CHECK_FALSE(purse.canAsk());
  CHECK(purse.due({}, self, 11).empty());
  const std::vector<coop::BattleThrow> other{thrown(7, 3, coop::BattleThrowStage::Hand)};
  CHECK(purse.due(other, self, 12).empty());
  CHECK_FALSE(purse.canAsk());
  const std::vector<coop::BattleThrow> mine{thrown(8, self, coop::BattleThrowStage::Hand)};
  CHECK(purse.due(mine, self, 13) == std::vector<std::string>{"meat"});
  CHECK(purse.canAsk());
  const std::vector<coop::BattleThrow> landed{thrown(8, self, coop::BattleThrowStage::Landed)};
  CHECK(purse.due(landed, self, 14).empty());

  // A throw the host refused never shows: the item stays in the bag and the next one may be asked.
  purse.asked(20);
  CHECK(purse.due({}, self, 20 + CoopThrowPurse::WaitFrames).empty());
  CHECK_FALSE(purse.canAsk());
  CHECK(purse.due({}, self, 21 + CoopThrowPurse::WaitFrames).empty());
  CHECK(purse.canAsk());
  purse.reset();
  CHECK(purse.due(mine, self, 1) == std::vector<std::string>{"meat"});
}

TEST_CASE("a guest's strip keeps the host's command order") {
  const coop::BattleBegin begin = fourPlayers();
  coop::BattleFrame frame;
  frame.phase = coop::BattlePhase::Fight;
  frame.menu = {11, 1, 7, 6, 5, 4, 2, 8, 3};
  const std::vector<coop::BattleFighterState> fighters(5, {.hp = 100, .maxHp = 100});
  const dwe::screens::NameKeys names{nullptr, nullptr, nullptr};
  const dwe::screens::BattleView view = dwe::app::coopBattleViewOf({.begin = &begin,
                                                                    .frame = &frame,
                                                                    .fighters = fighters,
                                                                    .role = coop::BattleRole::Ally,
                                                                    .self = 3},
                                                                   names);
  std::vector<std::uint8_t> shown;
  for (const dwe::screens::CommandEntry& entry : view.menu) {
    shown.push_back(static_cast<std::uint8_t>(entry.command));
  }
  CHECK(shown == frame.menu);
}

TEST_CASE("a guest's battle HUD shows its own partner first and the other partners as allies") {
  const coop::BattleBegin begin = fourPlayers();
  const std::vector<coop::BattleFighterState> fighters{
      {.hp = 100, .mp = 10, .maxHp = 200, .maxMp = 20},
      {.hp = 300, .maxHp = 300},
      {.hp = 0, .maxHp = 250, .down = true},
      {.hp = 150, .mp = 30, .maxHp = 150, .maxMp = 40},
      {.hp = 0, .mp = 5, .maxHp = 180, .maxMp = 50, .down = true, .reviveSeconds = 7}};
  coop::BattleFrame frame;
  frame.phase = coop::BattlePhase::Fight;
  frame.command = 2;
  frame.menu = {1, 2, 8};
  frame.bagAvailable = true;
  const dwe::screens::NameKeys names{nullptr, nullptr, nullptr};
  CHECK(dwe::app::coopOwnFighterOf(begin, coop::BattleRole::Ally, 3) == 4);
  CHECK(dwe::app::coopOwnFighterOf(begin, coop::BattleRole::Starter, 2) == 0);
  CHECK(dwe::app::coopOwnFighterOf(begin, coop::BattleRole::Helper, 5) == 0);

  const dwe::screens::BattleView ally = dwe::app::coopBattleViewOf({.begin = &begin,
                                                                    .frame = &frame,
                                                                    .fighters = fighters,
                                                                    .role = coop::BattleRole::Ally,
                                                                    .self = 3},
                                                                   names);
  REQUIRE(ally.fighters.size() == 3);
  CHECK(ally.fighters[0].id == 4);
  CHECK(ally.fighters[0].fainted);
  CHECK(ally.fighters[0].reviveSeconds == 7);
  CHECK(ally.reviveSeconds == 7);
  CHECK(ally.fighters[1].id == 1);
  CHECK(ally.fighters[2].fainted);
  REQUIRE(ally.allies.size() == 2);
  CHECK(ally.allies[0].id == 0);
  CHECK(ally.allies[1].id == 3);
  CHECK(ally.allies[1].mp == 30);
  CHECK(ally.bagAvailable);
  REQUIRE(ally.menu.size() == 3);
  CHECK(ally.menu[1].command == dwe::game::battle::Command::Attack);
  CHECK(ally.menu[1].current);
  CHECK(ally.menu[1].icon == "command-2");
  CHECK(ally.menu[2].labelKey == "battle.command.technique_1");
  CHECK(ally.menu[2].icon.empty());

  const dwe::screens::BattleView helper =
      dwe::app::coopBattleViewOf({.begin = &begin,
                                  .frame = &frame,
                                  .fighters = fighters,
                                  .role = coop::BattleRole::Helper,
                                  .self = 5},
                                 names);
  CHECK(helper.fighters[0].id == 0);
  CHECK(helper.allies.size() == 2);
  CHECK(helper.menu.empty());
}

TEST_CASE("a guest's battle HUD letters the foes of one species as the host's does") {
  coop::BattleBegin begin = fourPlayers();
  begin.species[2] = begin.species[1];
  const dwe::screens::NameKeys names{nullptr, nullptr, nullptr};
  dwe::app::CoopBattleViewSource source;
  source.begin = &begin;
  source.role = coop::BattleRole::Starter;
  source.self = 2;
  const dwe::screens::BattleView view = dwe::app::coopBattleViewOf(source, names);
  REQUIRE(view.fighters.size() == 3);
  CHECK(view.fighters[0].tag.empty());
  CHECK(view.fighters[1].tag == "A");
  CHECK(view.fighters[2].tag == "B");
}

TEST_CASE("a duelist sees its own partner and the other duelist's as the foe (#458)") {
  const coop::BattleBegin begin{.battle = 4,
                                .starter = 1,
                                .ask = 3,
                                .mapId = "m",
                                .enemyNpcs = {coop::allyFigureSlot(3)},
                                .species = {"botamon", "tokomon"},
                                .fixedFight = true,
                                .allies = {},
                                .duelRival = 3};
  const std::vector<coop::BattleFighterState> fighters{{.hp = 77, .maxHp = 90},
                                                       {.hp = 94, .maxHp = 100}};
  const dwe::screens::NameKeys names{nullptr, nullptr, nullptr};
  CHECK(dwe::app::coopOwnFighterOf(begin, coop::BattleRole::Ally, 3) == 1);
  const dwe::screens::BattleView rival = dwe::app::coopBattleViewOf(
      {.begin = &begin, .fighters = fighters, .role = coop::BattleRole::Ally, .self = 3}, names);
  REQUIRE(rival.fighters.size() == 2);
  CHECK(rival.fighters[0].id == 1);
  CHECK(rival.fighters[1].id == 0);
  CHECK(rival.allies.empty());
  const dwe::screens::BattleView starter = dwe::app::coopBattleViewOf(
      {.begin = &begin, .fighters = fighters, .role = coop::BattleRole::Starter, .self = 1}, names);
  REQUIRE(starter.fighters.size() == 2);
  CHECK(starter.fighters[0].id == 0);
  CHECK(starter.fighters[1].id == 1);
  CHECK(starter.allies.empty());
}

TEST_CASE("a guest's camera eases toward the middle of the host's fighters") {
  CHECK_FALSE(coopFightCentre({}).has_value());
  const std::vector<coop::BattleFigure> figures{
      {.slot = coop::PartnerFigureSlot, .x = 100, .z = 300},
      {.slot = 4, .x = 500, .z = 700},
      {.slot = 7, .x = 300, .z = -100}};
  const std::optional<glm::vec2> centre = coopFightCentre(figures);
  REQUIRE(centre.has_value());
  CHECK(centre->x == doctest::Approx(300.0));
  CHECK(centre->y == doctest::Approx(300.0));
  const glm::vec2 from{0.0F, 0.0F};
  const glm::vec2 to{100.0F, 0.0F};
  const glm::vec2 oneFrame = coopFollowFight(from, to, 1);
  CHECK(oneFrame.x > 0.0F);
  CHECK(oneFrame.x < 100.0F);
  CHECK(coopFollowFight(oneFrame, to, 1).x == doctest::Approx(coopFollowFight(from, to, 2).x));
  CHECK(coopFollowFight(from, to, 120).x == doctest::Approx(100.0).epsilon(0.001));
  CHECK(coopFollowFight(to, to, 5).x == doctest::Approx(100.0));
}

TEST_CASE("the enemies of the host's battle a guest left touch no one in its game (#444)") {
  using dwe::app::coopContactsBesides;
  using dwe::app::coopFightersLeftBe;
  namespace field = dwe::game::field;
  CHECK(coopFightersLeftBe(true, false, false, true));
  CHECK_FALSE(coopFightersLeftBe(true, true, false, true));
  CHECK_FALSE(coopFightersLeftBe(true, false, false, false));
  CHECK_FALSE(coopFightersLeftBe(false, false, false, true));
  CHECK_FALSE(coopFightersLeftBe(true, false, true, true));

  dwe::scene::World world;
  field::FieldNpcs npcs{world, field::testing::originalRules().npc, 1.0F / 30.0F};
  const std::vector<dwe::assets::MapNpc> records = dwe::app::test::npcRow(3, 40, 8);
  dwe::app::test::spawnRow(npcs, records, 40);
  std::vector<field::NpcContact> contacts;
  for (std::size_t slot = 0; slot < records.size(); ++slot) {
    const auto entity = npcs.roster().entityAt(slot);
    REQUIRE(entity.has_value());
    contacts.push_back({.scriptId = records[slot].scriptId,
                        .entity = *entity,
                        .cause = field::NpcContactCause::Touch});
  }
  const std::vector<std::size_t> fighters{0, 2};
  const auto free = coopContactsBesides(contacts, fighters, npcs);
  REQUIRE(free.size() == 1);
  CHECK(free.front().scriptId == 9);
  CHECK(coopContactsBesides(contacts, {}, npcs).size() == 3);
}
