#include <Battle.hpp>
#include <BattleAdapter.hpp>
#include <InventoryAdapter.hpp>
#include <PartnerMoves.hpp>
#include <PartnerState.hpp>
#include <SaveAutosave.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "AdapterRig.hpp"
#include "BattleAdapterRig.hpp"

namespace items = dwe::game::inventory::testing;
using dwe::game::battle::BattleKind;
using dwe::game::battle::BattleResult;
using dwe::game::battle::Outcome;
using dwe::game::partner::PartnerState;
using dwe::game::partner::Stat;
using dwe::game::save::AutosaveReason;
using dwe::game::save::MemorySaveStorage;
using dwe::session::BattleRequest;
using dwe::session::testing::autosavedFor;
using dwe::session::testing::changePartner;
using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
using namespace dwe::session::testing::battle_rig;

namespace {

// What `result` leaves once the battle adapter gives it to the session.
dwe::session::BattleAftermath finished(BattleRigAdapters& adapters,
                                       dwe::session::GameSession& session,
                                       const BattleResult& result) {
  auto aftermath = adapters.battle->finish(session, result);
  REQUIRE_MESSAGE(aftermath.has_value(), errorOf(aftermath));
  return std::move(*aftermath);
}

// The partner's HP, and its maximum, at FullHp.
void fillHp(PartnerState& state) {
  state.stats.base[Stat::Hp] = FullHp;
  state.stats.currentHp = FullHp;
}

} // namespace

TEST_CASE(
    "a won battle gives the partner its HP, raises, care, minutes, moves and bits, leaves the drops on the ground, and autosaves") {
  const TestPacks packs;
  MemorySaveStorage storage;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters, &storage);
  const PartnerState before = session->partner().state();
  const std::int32_t minute = session->clock().time().minute;
  const std::int32_t money = adapters.inventory->inventory().money();
  const std::int32_t tonics =
      adapters.inventory->inventory().countOf(items::handleOf(items::Tonic));
  BattleResult result = victory();
  result.recruitJoined = "foe";
  const auto aftermath = finished(adapters, *session, result);
  const PartnerState& after = session->partner().state();
  CHECK(after.stats.currentHp == 40);
  CHECK(after.stats.currentMp == 30);
  CHECK(after.stats.base[Stat::Hp] == before.stats.base[Stat::Hp] + 10);
  CHECK(after.stats.base[Stat::Offense] == before.stats.base[Stat::Offense] + 3);
  CHECK(aftermath.statGains[Stat::Brain] == 2);
  CHECK(after.mood.happiness == before.mood.happiness + 2);
  CHECK(after.mood.tiredness == before.mood.tiredness + 5);
  CHECK(after.evolution.battles == before.evolution.battles + 1);
  CHECK(session->clock().time().minute == (minute + 20) % 60);
  CHECK(aftermath.learnedMoves == std::vector<std::string>{"dynamite_kick"});
  CHECK(dwe::session::knows(adapters.battle->moveBook().moves(), "dynamite_kick"));
  CHECK(adapters.inventory->inventory().money() == money + BattleRigBits);
  CHECK(adapters.inventory->inventory().countOf(items::handleOf(items::Tonic)) == tonics);
  CHECK(aftermath.drops == result.drops);
  CHECK(aftermath.recruitJoined == "foe");
  CHECK(autosavedFor(*session, AutosaveReason::BattleEnd));
}

TEST_CASE("a lost battle costs a life and items from the bag, and its hour costs lifetime") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  for (const std::string_view item :
       {items::Tonic, items::Ether, items::Bandage, items::Bun, items::Steak}) {
    CHECK(adapters.inventory->inventory().add(items::handleOf(item), 1).taken());
  }
  const PartnerState before = session->partner().state();
  BattleResult result;
  result.outcome = Outcome::Defeat;
  result.care = {.happiness = -30, .discipline = -20, .tiredness = 0, .battles = 0};
  result.livesLost = 1;
  result.elapsedMinutes = 20;
  result.hourCrossed = true;
  result.lifetimeHoursLost = 1;
  const auto aftermath = finished(adapters, *session, result);
  const PartnerState& after = session->partner().state();
  CHECK(after.life.lives == before.life.lives - 1);
  CHECK(after.life.remainingLifetime == before.life.remainingLifetime - 1);
  CHECK(after.evolution.battles == before.evolution.battles);
  for (const auto& lost : aftermath.itemsLost) {
    CHECK(adapters.inventory->inventory().countOf(lost.item) == 0);
  }
}

TEST_CASE("a tournament's battle asks for the tournament's autosave besides the battle's end") {
  const TestPacks packs;
  MemorySaveStorage storage;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters, &storage);
  BattleResult result = victory();
  result.kind = BattleKind::Tournament;
  REQUIRE(adapters.battle->finish(*session, result).has_value());
  CHECK(autosavedFor(*session, AutosaveReason::TournamentResult));
}

TEST_CASE("a recruit that joins asks for its autosave") {
  const TestPacks packs;
  MemorySaveStorage storage;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters, &storage);
  BattleResult result = victory();
  result.recruitJoined = "foe";
  REQUIRE(adapters.battle->finish(*session, result).has_value());
  CHECK(autosavedFor(*session, AutosaveReason::RecruitJoin));
}

TEST_CASE(
    "a battle started by the session runs to its end and its result goes back to the partner") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  changePartner(*session, [](PartnerState& state) {
    fillHp(state);
    state.stats.base[Stat::Offense] = 500;
    state.mood.discipline = 100;
  });
  auto battle = adapters.battle->start(*session, duelWithFoe());
  REQUIRE_MESSAGE(battle.has_value(), errorOf(battle));
  CHECK(battle->state().partner().position == dwe::game::battle::Point{.x = 0, .z = -600});
  battle_test::runToEnd(*battle);
  REQUIRE(battle->result().has_value());
  const BattleResult result = battle->result().value_or(BattleResult{});
  CHECK(result.outcome == Outcome::Victory);
  CHECK(result.recruitJoined == "foe");
  const auto aftermath = finished(adapters, *session, result);
  CHECK(session->partner().state().stats.currentHp == result.partnerHp);
  CHECK(session->partner().state().evolution.battles == 1);
}

TEST_CASE("a story battle the session starts as scripted offers no Run and refuses a flee") {
  // btl.c: handleBattleStart: FLEE_DISABLED[0] (trigger 1); battle_tick.c: handleCommands skips Run
  // on the strip, so the fight ends only by winning or losing.
  using dwe::game::battle::Command;
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  auto free = adapters.battle->start(*session, duelWithFoe());
  REQUIRE_MESSAGE(free.has_value(), errorOf(free));
  CHECK(std::ranges::find(free->menu(), Command::Flee) != free->menu().end());

  BattleRequest request = duelWithFoe();
  request.scripted = true;
  auto fixed = adapters.battle->start(*session, std::move(request));
  REQUIRE_MESSAGE(fixed.has_value(), errorOf(fixed));
  CHECK(std::ranges::find(fixed->menu(), Command::Flee) == fixed->menu().end());
  CHECK_FALSE(fixed->command(Command::Flee).has_value());
}

TEST_CASE(
    "an item thrown in battle is consumed at once and lands with the throw; field items stay in the bag") {
  using dwe::game::inventory::UseOutcome;
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  changePartner(*session, [](PartnerState& state) { fillHp(state); });
  dwe::game::inventory::Inventory& bag = adapters.inventory->inventory();
  bag.add(items::handleOf(items::Tonic), 2);
  bag.add(items::handleOf(items::Bandage), 1);
  auto battle = adapters.battle->start(*session, duelWithFoe());
  REQUIRE_MESSAGE(battle.has_value(), errorOf(battle));

  // inventory.c: selectOptionMenu: in battle only item_color 1 and 2.
  const auto bandage = adapters.battle->throwItem(*battle, items::handleOf(items::Bandage));
  REQUIRE_MESSAGE(bandage.has_value(), errorOf(bandage));
  CHECK(bandage->outcome == UseOutcome::NotUsableHere);
  CHECK(bag.countOf(items::handleOf(items::Bandage)) == 1);
  CHECK_FALSE(battle->itemInFlight());

  // main.c: startThrowingItem: removeItem when thrown; one item on its way at a time.
  const auto tonic = adapters.battle->throwItem(*battle, items::handleOf(items::Tonic));
  REQUIRE_MESSAGE(tonic.has_value(), errorOf(tonic));
  CHECK(tonic->outcome == UseOutcome::Used);
  CHECK(bag.countOf(items::handleOf(items::Tonic)) == 1);
  CHECK(battle->itemInFlight());
  CHECK_FALSE(adapters.battle->throwItem(*battle, items::handleOf(items::Tonic)).has_value());
  CHECK(bag.countOf(items::handleOf(items::Tonic)) == 1);
  bool landed = false;
  while (battle->itemInFlight() && !battle->finished()) {
    landed =
        battle_test::hasEvent(battle->step(), dwe::game::battle::EventKind::ItemLanded) || landed;
  }
  CHECK(landed);
}
