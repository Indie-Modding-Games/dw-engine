#include <dwe/game/battle/folder/formulas.hpp>
#include <dwe/game/battle/motion.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include "folder_kit.hpp"

using namespace folder_test;

TEST_CASE("the order queue holds two and the newest replaces the last waiting one") {
  Battle battle = startBattle(folderDuel(evenStats(300, 100), evenStats(300, 100)), 1);
  REQUIRE(battle.order(0, 1));
  REQUIRE(battle.order(1, 1));
  REQUIRE(battle.order(1, std::nullopt));
  const FolderFighter& own = *battle.folderOf(PartnerId);
  REQUIRE(own.queue.size() == OrderQueueSize);
  CHECK(own.queue[0].slot == 0);
  CHECK(own.queue[1].id == 3);
  CHECK_FALSE(own.queue[1].target.has_value());
  CHECK(own.lastEnd == OrderEnd::Replaced);
  CHECK(battle.cancelOrders());
  CHECK(battle.folderOf(PartnerId)->queue.empty());
}

TEST_CASE("a stunned partner refuses an order with the notice of why, and takes it after (#444)") {
  Battle battle = startBattle(
      folderDuel(evenStats(9999, 100), evenStats(9999, 100), {"punch", "shot"}, {"stun_slap"}), 1);
  const Fighter& partner = battle.state().partner();
  for (std::int64_t frame = 0; frame < 6000 && !partner.status.stunned; ++frame) {
    battle.step();
  }
  REQUIRE(partner.status.stunned);
  CHECK(battle.orderProblem(0) == OrderProblem::Stunned);
  CHECK_FALSE(battle.order(0, 1));
  const FolderFighter& own = *battle.folderOf(PartnerId);
  CHECK(own.queue.empty());
  REQUIRE(own.notice.has_value());
  CHECK(own.notice->end == OrderEnd::Invalid);
  CHECK(own.notice->problem == OrderProblem::Stunned);
  CHECK(own.lastProblem == OrderProblem::Stunned);
  for (std::int64_t frame = 0; frame < 6000 && partner.status.stunned; ++frame) {
    battle.step();
  }
  REQUIRE_FALSE(partner.status.stunned);
  CHECK(battle.orderProblem(0) != OrderProblem::Stunned);
  REQUIRE(battle.order(0, 1));
  CHECK((own.queue.size() == 1 || own.active.has_value()));
}

TEST_CASE("without orders the partner only moves by its stance and never attacks") {
  Battle battle = startBattle(folderDuel(evenStats(300, 100), evenStats(300, 100)), 3);
  const BattleEvents events = runFrames(battle, 300);
  CHECK(eventsOf(events, EventKind::AttackStarted, PartnerId).empty());
  CHECK(battle.state().fighters.at(1).hp == 300);
}

TEST_CASE("a folder battle starts the partner in the setup's stance, aggressive by default") {
  Battle charging = startBattle(folderDuel(evenStats(300, 100), evenStats(300, 100)), 3);
  CHECK(charging.folderOf(PartnerId)->stance == Stance::Aggressive);
  const Point from = charging.state().fighters[PartnerId].position;
  runFrames(charging, 60);
  CHECK(charging.state().fighters[PartnerId].position != from);

  BattleSetup setup = folderDuel(evenStats(300, 100), evenStats(300, 100));
  setup.startStance = Stance::Hold;
  Battle holding = startBattle(std::move(setup), 3);
  CHECK(holding.folderOf(PartnerId)->stance == Stance::Hold);
  CHECK(holding.state().commandsOf(PartnerId).current == Command::Moderate);
  const Point stays = holding.state().fighters[PartnerId].position;
  const BattleEvents events = runFrames(holding, 60);
  CHECK(eventsOf(events, EventKind::StanceChanged, PartnerId).empty());
  CHECK(holding.state().fighters[PartnerId].position == stays);
}

TEST_CASE("every co-op ally starts a folder battle in its own player's stance") {
  BattleSetup setup = folderDuel(evenStats(300, 100), evenStats(300, 100));
  setup.allies.push_back(
      {.partner = fighterWith("buddy", evenStats(300, 100), {"punch"}, {.x = 300, .z = 0}),
       .condition = {},
       .tamer = {.x = 300, .z = -800},
       .owner = 1,
       .startStance = Stance::Hold});
  setup.allies.push_back(
      {.partner = fighterWith("pal", evenStats(300, 100), {"punch"}, {.x = -300, .z = 0}),
       .condition = {},
       .tamer = {.x = -300, .z = -800},
       .owner = 2});
  Battle battle = startBattle(std::move(setup), 3);
  REQUIRE(battle.state().allies.size() == 2);
  const FighterId holding = battle.state().allies[0].id;
  const FighterId charging = battle.state().allies[1].id;
  CHECK(battle.folderOf(PartnerId)->stance == Stance::Aggressive);
  CHECK(battle.folderOf(holding)->stance == Stance::Hold);
  CHECK(battle.state().commandsOf(holding).current == Command::Moderate);
  CHECK(battle.folderOf(charging)->stance == Stance::Aggressive);
  const Point stays = battle.state().fighters[holding].position;
  runFrames(battle, 60);
  CHECK(battle.state().fighters[holding].position == stays);
}

TEST_CASE(
    "a co-op ally on guard steps between the partner it covers and that partner's foe (#433)") {
  BattleSetup setup = folderDuel(evenStats(3000, 100), evenStats(3000, 100));
  setup.startStance = Stance::Hold;
  setup.allies.push_back(
      {.partner = fighterWith("buddy", evenStats(3000, 100), {"punch"}, {.x = 900, .z = -700}),
       .condition = {},
       .tamer = {.x = 900, .z = -1200},
       .owner = 1,
       .startStance = Stance::Guard});
  Battle battle = startBattle(std::move(setup), 3);
  const FighterId guard = battle.state().allies[0].id;
  REQUIRE(battle.folderOf(guard)->stance == Stance::Guard);
  runFrames(battle, 240);
  const Point ward = battle.state().fighters[PartnerId].position;
  const Point foe = battle.state().fighters[1].position;
  const Point at = battle.state().fighters[guard].position;
  CHECK(distanceSquared(at, foe) < distanceSquared(ward, foe));
  const std::int64_t alongX = foe.x - ward.x;
  const std::int64_t alongZ = foe.z - ward.z;
  const std::int64_t offX = at.x - ward.x;
  const std::int64_t offZ = at.z - ward.z;
  CHECK(offX * alongX + offZ * alongZ > 0);
  const std::int64_t side = offX * alongZ - offZ * alongX;
  const std::int64_t reach = battle.state().fighters[guard].combatant.radius * 2;
  CHECK(side * side < reach * reach * (alongX * alongX + alongZ * alongZ));
}

TEST_CASE("an order runs its whole cycle and hits the ordered target") {
  Battle battle = startBattle(folderDuel(evenStats(300, 200), evenStats(1500, 50)), 5);
  REQUIRE(battle.setStance(Stance::Hold));
  REQUIRE(battle.order(1, 1));
  BattleEvents events = runFrames(battle, 400);
  const std::vector<OrderPhase> phases = phasesOf(events, PartnerId);
  REQUIRE(phases.size() >= 5);
  CHECK(phases[0] == OrderPhase::Processing);
  CHECK(phases[1] == OrderPhase::Positioning);
  CHECK(phases[2] == OrderPhase::Preparing);
  CHECK(phases[3] == OrderPhase::Executing);
  CHECK(phases[4] == OrderPhase::Recovering);
  const std::vector<BattleEvent> started = eventsOf(events, EventKind::AttackStarted, PartnerId);
  REQUIRE_FALSE(started.empty());
  CHECK(started.front().move == refOf(testCatalog(), "shot"));
  CHECK(started.front().other == FighterId{1});
  CHECK(started.size() == 1);
  CHECK_FALSE(eventsOf(events, EventKind::OrderDone, PartnerId).empty());
  CHECK(battle.folderOf(PartnerId)->phase == OrderPhase::Idle);
}

TEST_CASE("a melee order walks a partner with clips into contact and lands") {
  BattleSetup setup =
      folderDuel(evenStats(300, 200), evenStats(1500, 50), {"punch", "shot"}, {"shot"});
  Battle battle = startBattle(std::move(setup), 5);
  const ClipMotion stance{.steps = {RootStep{}}, .repeatFrom = 0};
  const ClipMotion walk{.steps = {RootStep{.side = 0, .forward = 30}}, .repeatFrom = 0};
  const ClipMotion move{.steps = std::vector<RootStep>(20), .repeatFrom = std::nullopt};
  const FighterClips clips{{0x21, stance}, {0x22, stance}, {0x23, walk},
                           {0x24, walk},   {0x2E, move},   {0x2F, move}};
  for (FighterId id = 0; id < battle.state().fighters.size(); ++id) {
    battle.setClips(id, clips);
  }
  REQUIRE(battle.order(0, 1));
  const BattleEvents first = runFrames(battle, 300);
  REQUIRE(battle.folderOf(PartnerId)->phase == OrderPhase::Idle);
  REQUIRE(battle.order(0, 1));
  const BattleEvents second = runFrames(battle, 300);
  CHECK(eventsOf(first, EventKind::OrderInvalid, PartnerId).empty());
  CHECK(eventsOf(second, EventKind::OrderInvalid, PartnerId).empty());
  const std::vector<BattleEvent> started = eventsOf(second, EventKind::AttackStarted, PartnerId);
  REQUIRE_FALSE(started.empty());
  CHECK(started.front().move == refOf(testCatalog(), "punch"));
}

TEST_CASE("an order the partner cannot pay is invalid and says why") {
  BattleSetup setup = folderDuel(evenStats(300, 100), evenStats(300, 100));
  setup.partner.mp = 0;
  Battle battle = startBattle(std::move(setup), 1);
  CHECK(battle.orderProblem(1) == OrderProblem::NotEnoughMp);
  CHECK(battle.orderProblem(2) == OrderProblem::EmptySlot);
  REQUIRE(battle.order(1, 1));
  const BattleEvents events = runFrames(battle, 60);
  const std::vector<BattleEvent> invalid = eventsOf(events, EventKind::OrderInvalid, PartnerId);
  REQUIRE(invalid.size() == 1);
  CHECK(invalid.front().amount == static_cast<std::int32_t>(OrderProblem::NotEnoughMp));
  CHECK(eventsOf(events, EventKind::AttackStarted, PartnerId).empty());
}

TEST_CASE("an order that ends other than done is told for a while") {
  Battle battle = startBattle(folderDuel(evenStats(300, 100), evenStats(300, 100)), 1);
  REQUIRE(battle.order(0, 1));
  REQUIRE(battle.cancelOrders());
  const FolderFighter& own = *battle.folderOf(PartnerId);
  CHECK(own.lastEnd == OrderEnd::Cancelled);
  CHECK(own.lastProblem == OrderProblem::ByTrainer);
  REQUIRE(own.lastOrder.has_value());
  CHECK(own.lastOrder->slot == 0);
  REQUIRE(own.notice.has_value());
  CHECK(own.notice->end == OrderEnd::Cancelled);
  CHECK(own.notice->frames == OrderNoticeFrames);
  runFrames(battle, OrderNoticeFrames + 1);
  CHECK_FALSE(battle.folderOf(PartnerId)->notice.has_value());
}

TEST_CASE("the folder battle is deterministic") {
  const auto run = [] {
    Battle battle = startBattle(folderDuel(evenStats(400, 150), evenStats(400, 120)), 11);
    std::vector<std::uint64_t> sums;
    for (std::size_t round = 0; round < 6; ++round) {
      (void)battle.order(round % 2, 1);
      (void)runFrames(battle, 80);
      sums.push_back(battle.checksum());
    }
    return sums;
  };
  CHECK(run() == run());
}

TEST_CASE("an aggressive partner under attack still lands its order") {
  Battle battle = startBattle(folderDuel(evenStats(800, 100), evenStats(800, 100)), 5);
  REQUIRE(battle.order(1, 1));
  const BattleEvents events = runFrames(battle, 600);
  CHECK_FALSE(eventsOf(events, EventKind::AttackStarted, PartnerId).empty());
  CHECK(eventsOf(events, EventKind::OrderInvalid, PartnerId).empty());
  CHECK(std::ranges::count_if(events, [](const BattleEvent& event) {
          return event.fighter == PartnerId && event.kind == EventKind::OrderPhaseChanged &&
                 static_cast<OrderPhase>(event.amount) == OrderPhase::Processing;
        }) == 1);
}

TEST_CASE("a finisher from a full gauge lands its hit through hits, stuns and repeated presses") {
  // Three moving foes keep hitting the partner, one of them stunning it: a hit or a stun before the
  // finisher's hit gives the gauge back and the order retries it until the hit reaches its foe
  // (which may still block it), and pressing the finisher again while it is ordered does nothing.
  const MoveRef finisher = refOf(testCatalog(), "big_finish");
  for (std::uint64_t seed = 1; seed <= 12; ++seed) {
    CAPTURE(seed);
    BattleSetup setup = folderDuel(evenStats(9999, 100), evenStats(9999, 100),
                                   {"punch", "shot", "", "big_finish"}, {"punch", "stun_slap"});
    for (const std::int32_t x : {300, -300}) {
      setup.enemies.push_back(
          fighterWith("foe", evenStats(9999, 100), {"punch", "shot"}, {.x = x, .z = 500}));
    }
    Battle battle = startBattle(std::move(setup), seed);
    const Fighter& partner = battle.state().partner();
    CHECK_FALSE(battle.order(FinisherSlot, 1));
    for (std::int64_t frame = 0; frame < 8000 && partner.finisherProgress < partner.finisherGoal;
         ++frame) {
      if (battle.folderOf(PartnerId)->queue.empty() && !battle.folderOf(PartnerId)->active) {
        static_cast<void>(battle.order(0, 1));
      }
      battle.step();
    }
    REQUIRE(partner.finisherProgress == partner.finisherGoal);
    // A stunned partner refuses a new order (#444): the finisher is ordered once it stands again.
    for (std::int64_t frame = 0; frame < 3000 && partner.status.stunned; ++frame) {
      battle.step();
    }
    REQUIRE(battle.order(FinisherSlot, 1));
    bool landed = false;
    BattleEvents events;
    for (std::int64_t frame = 0; frame < 3000 && !landed; ++frame) {
      if (frame % 120 == 60) {
        CHECK_FALSE(battle.order(FinisherSlot, 1));
      }
      const BattleEvents& step = battle.step();
      events.insert(events.end(), step.begin(), step.end());
      landed = std::ranges::any_of(step, [&](const BattleEvent& event) {
        const bool reached = event.kind == EventKind::AttackHit ||
                             event.kind == EventKind::AttackBlocked ||
                             event.kind == EventKind::AttackMissed;
        return reached && event.other == PartnerId && event.move == finisher;
      });
    }
    CHECK(landed);
    CHECK(eventsOf(events, EventKind::OrderInvalid, PartnerId).empty());
  }
}
