#include <Battle.hpp>
#include <BattleAdapter.hpp>
#include <InventoryAdapter.hpp>
#include <PartnerState.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "BattleAdapterRig.hpp"

using dwe::game::battle::BattleKind;
using dwe::game::battle::BattleResult;
using dwe::game::battle::Outcome;
using dwe::game::partner::PartnerState;
using dwe::game::partner::Stat;
using dwe::session::BattleRequest;
using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
using namespace dwe::session::testing::battle_rig;

namespace {

// The battle the adapter starts on `request`.
dwe::game::battle::Battle startedMatch(BattleRigAdapters& adapters,
                                       dwe::session::GameSession& session, BattleRequest request) {
  auto battle = adapters.battle->start(session, std::move(request));
  REQUIRE_MESSAGE(battle.has_value(), errorOf(battle));
  return std::move(*battle);
}

} // namespace

TEST_CASE(
    "std_main.c STD_deinitializeCombat: a won match plays song 3, a lost one 4, a draw none") {
  const dwe::session::MatchMusic music{.font = 30, .fight = 2, .won = 3, .lost = 4};
  CHECK(music.endTrack(dwe::game::battle::Outcome::Victory, false) == 3);
  CHECK(music.endTrack(dwe::game::battle::Outcome::Defeat, false) == 4);
  CHECK_FALSE(music.endTrack(dwe::game::battle::Outcome::Defeat, true).has_value());
}

TEST_CASE("a visiting partner fights instead of the session's and leaves it untouched") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  dwe::session::VisitingPartner visitor = adapters.battle->fighters().visitorOf(*session);
  CHECK(visitor.species == "agum");
  CHECK(visitor.stats == session->partner().state().stats.base);
  // Another game's partner: its own stats, HP and moves (one slot past its row stays empty).
  visitor.stats[Stat::Hp] = 2000;
  visitor.stats[Stat::Offense] = 333;
  visitor.hp = 1500;
  visitor.mp = 12;
  // The visiting partner's equipped places keep the original's shape: the finisher's position in
  // the fifth slot, the fourth technique's place empty (BattleCombatant.hpp).
  visitor.equipped = {2, 40, std::nullopt, std::nullopt, FinisherPosition};
  visitor.condition.knownMoves = {"dynamite_kick"};
  const auto fighter = adapters.battle->fighters().visitingCombatant(visitor);
  REQUIRE_MESSAGE(fighter.has_value(), errorOf(fighter));
  CHECK(fighter->stats.maxHp == 2000);
  CHECK(fighter->stats.offense == 333);
  CHECK(fighter->hp == 1500);
  CHECK(fighter->moves.at(0) == "dynamite_kick");
  CHECK_FALSE(fighter->moves.at(1).has_value());
  CHECK(fighter->moves.at(dwe::game::battle::FinisherSlot) == "big_finish");

  BattleRequest request = duelWithFoe();
  request.visitor = visitor;
  auto battle = startedMatch(adapters, *session, std::move(request));
  CHECK(battle.state().partner().combatant.hp == 1500);
  CHECK(battle.state().partner().combatant.stats.offense == 333);

  // Its result: the bits are this world's, the partner here gets nothing of it.
  const PartnerState before = session->partner().state();
  const std::int32_t money = adapters.inventory->inventory().money();
  BattleResult lost = victory();
  lost.outcome = Outcome::Defeat;
  lost.livesLost = 1;
  const auto aftermath = adapters.battle->finishVisitor(*session, lost);
  REQUIRE_MESSAGE(aftermath.has_value(), errorOf(aftermath));
  CHECK(session->partner().state() == before);
  CHECK(adapters.inventory->inventory().money() == money + BattleRigBits);
  CHECK(aftermath->drops.size() == 1);
  CHECK(aftermath->itemsLost.empty());
  CHECK(adapters.battle->moveBook().moves().learned == std::vector<std::string>{"punch"});
}

TEST_CASE("a co-op ally fights beside the partner: a guest's visitor or this session's own") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  dwe::session::VisitingPartner visitor = adapters.battle->fighters().visitorOf(*session);
  visitor.hp = 900;
  BattleRequest request = duelWithFoe();
  request.visitor = visitor;
  // In a guest's battle the host's own partner joins beside the guest's.
  request.allies.push_back({.visitor = std::nullopt,
                            .partner = {.x = 300, .z = -600},
                            .tamer = {.x = 300, .z = -800},
                            .owner = 0});
  auto battle = startedMatch(adapters, *session, std::move(request));
  const dwe::game::battle::BattleState& state = battle.state();
  REQUIRE(state.allies.size() == 1);
  const dwe::game::battle::Fighter& ally = state.fighters.at(state.allies.front().id);
  CHECK(ally.combatant.species == "agum");
  CHECK(ally.combatant.hp == session->partner().state().stats.currentHp);
  CHECK(ally.position.x == 300);
  CHECK(state.partner().combatant.hp == 900);
  // Throws from the ally's player land on it.
  CHECK(battle.bagAvailableFor(state.allies.front().id));
}

TEST_CASE("a friendly duel: the other player's partner is the commanded rival, nothing at stake") {
  using dwe::game::battle::Command;
  using dwe::game::battle::RivalId;
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  dwe::session::VisitingPartner rival = adapters.battle->fighters().visitorOf(*session);
  rival.hp = 700;
  rival.condition.discipline = 33;
  BattleRequest request = duelWithFoe();
  request.enemies.clear();
  request.recruitOnVictory.reset();
  request.kind = BattleKind::Versus;
  request.timeLimit = 90;
  request.duel =
      dwe::session::BattleDuel{.rival = rival, .position = {.x = 0, .z = 500}, .owner = 2};
  auto battle = startedMatch(adapters, *session, std::move(request));
  const dwe::game::battle::BattleState& state = battle.state();
  REQUIRE(state.fighters.size() == 2);
  CHECK(state.versus());
  CHECK(state.fighters.at(RivalId).combatant.hp == 700);
  CHECK(state.fighters.at(RivalId).position.z == 500);
  CHECK(state.rival->discipline == 33);
  CHECK(std::ranges::contains(battle.menuOf(RivalId), Command::Flee));

  const PartnerState before = session->partner().state();
  REQUIRE(battle.command(Command::Flee, RivalId));
  REQUIRE(battle.finished());
  CHECK(battle.result()->outcome == Outcome::Victory);
  CHECK(session->partner().state() == before);
}

TEST_CASE("in a Folder game the partner still attacks in a fight it has alone") {
  using dwe::game::battle::BattleSystemId;
  const TestPacks packs;
  BattleRigAdapters adapters;
  dwe::session::SessionDesc desc = dwe::session::testing::testSessionDesc(packs.files());
  desc.modeId = "folder";
  desc.battle = "folder";
  desc.species = dwe::session::testing::fixtureFormsTable();
  desc.systems = battleSystems(packs, adapters, nullptr);
  const auto session = dwe::session::testing::startedSession(std::move(desc));
  CHECK(startedMatch(adapters, *session, duelWithFoe()).system() == BattleSystemId::Folder);

  BattleRequest request = duelWithFoe();
  request.tamerless = true;
  auto battle = startedMatch(adapters, *session, std::move(request));
  CHECK(battle.system() == BattleSystemId::Classic);
  constexpr int MostFrames = 3000;
  for (int frame = 0; frame < MostFrames && !battle.finished(); ++frame) {
    battle.step();
  }
  REQUIRE(battle.finished());
  CHECK(battle.result()->outcome == Outcome::Victory);
}
