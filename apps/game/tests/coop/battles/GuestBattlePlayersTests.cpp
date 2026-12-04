// A guest's battle when players go: an ally whose player left and a guest away from the battle.

#include <doctest/doctest.h>

#include "GuestBattleSide.hpp"

using namespace dwe::app::test::guest_battle;

TEST_CASE("an ally whose player left runs off, then no HUD lists it nor takes its items") {
  const auto species = speciesTable();
  const NameKeys names{&species, nullptr, &battle_test::testCatalog()};
  constexpr coop::PlayerId Leaver = 2;
  BattleSetup setup =
      battle_test::duel(battle_test::evenStats(400, 100), battle_test::evenStats(400, 100));
  for (const coop::PlayerId owner : {Guest, Leaver}) {
    setup.allies.push_back(
        {.partner = battle_test::fighterWith("buddy", battle_test::evenStats(400, 100), {"punch"},
                                             {.x = 300, .z = 0}),
         .condition =
             {.discipline = 50, .tiredness = 0, .sick = false, .injured = false, .knownMoves = {}},
         .tamer = {.x = 300, .z = -800},
         .owner = owner});
  }
  Battle battle = battle_test::startBattle(std::move(setup), 5);
  const FighterId own = battle.state().allies.front().id;
  const FighterId leaver = battle.state().allies.back().id;
  coop::BattleBegin begin = beginOf(battle);
  begin.allies = {Guest, Leaver};
  GuestSide guest;
  guest.begin(begin);
  REQUIRE(guest.see(battle, own, names).allies.size() == 2);
  const coop::BattleRole role = *guest.mirror.role();
  CHECK(dwe::app::coopNextThrowTarget(*guest.mirror.running(), role, Guest,
                                      dwe::game::battle::PartnerId, 1,
                                      guest.mirror.frame()->fighters) == leaver);

  dwe::app::withdrawCoopAlly(battle, leaver);
  while (!battle.finished() && !battle.state().fighters[leaver].gone() &&
         battle.state().frame < 20000) {
    battle.step();
  }
  REQUIRE_FALSE(battle.finished());
  REQUIRE(battle.state().fighters[leaver].departure == dwe::game::battle::Departure::Fled);
  const BattleView seen = guest.see(battle, own, names);
  CHECK(guest.mirror.frame()->fighters.at(leaver).ranOff);
  CHECK_FALSE(guest.mirror.frame()->fighters.at(own).ranOff);
  REQUIRE(seen.allies.size() == 1);
  CHECK(seen.allies.front().id == dwe::game::battle::PartnerId);
  CHECK_FALSE(dwe::app::coopNextThrowTarget(*guest.mirror.running(), role, Guest,
                                            dwe::game::battle::PartnerId, 1,
                                            guest.mirror.frame()->fighters)
                  .has_value());
  const BattleView host = dwe::screens::battleViewOf(battle, names);
  REQUIRE(host.allies.size() == 1);
  CHECK(host.allies.front().nameKey == names.species("buddy"));
}

TEST_CASE("a guest away from the host's battle takes off its beaten enemies once back on its map") {
  const coop::BattleEnd end{.battle = 3,
                            .outcome = coop::BattleOutcome::Victory,
                            .leftMap = {4, -2, 7},
                            .bits = 0,
                            .spoils = std::nullopt};
  CHECK(dwe::app::coopBeatenNpcsHere(end, "canyon", "canyon") == std::vector<std::size_t>{4, 7});
  CHECK(dwe::app::coopBeatenNpcsHere(end, "canyon", "forest").empty());
  CHECK(dwe::app::coopBeatenNpcsHere(end, "", "").empty());
}
