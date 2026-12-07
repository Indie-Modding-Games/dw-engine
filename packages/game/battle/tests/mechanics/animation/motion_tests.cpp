#include <Battle.hpp>
#include <BattleFlights.hpp>
#include <BattleMotion.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MotionKit.hpp"

using namespace motion_test;

TEST_CASE("a clip's root steps run once, or on from their repeat frame forever") {
  const ClipMotion once{.steps = {{.side = 0, .forward = 1}, {.side = 2, .forward = 3}},
                        .repeatFrom = std::nullopt};
  CHECK(once.length() == 2);
  CHECK(once.stepAt(1) == RootStep{.side = 2, .forward = 3});
  CHECK_FALSE(once.stepAt(2).has_value());
  CHECK_FALSE(once.ended(1));
  CHECK(once.ended(2));

  const ClipMotion loop{
      .steps = {{.side = 0, .forward = 1}, {.side = 0, .forward = 2}, {.side = 0, .forward = 3}},
      .repeatFrom = 1};
  CHECK(loop.stepAt(3) == RootStep{.side = 0, .forward = 2});
  CHECK(loop.stepAt(4) == RootStep{.side = 0, .forward = 3});
  CHECK(loop.stepAt(5) == RootStep{.side = 0, .forward = 2});
  CHECK_FALSE(loop.ended(100));
}

namespace {

struct RootSteps {
  std::int32_t walked = 0;
  std::int32_t pushed = 0;
};

// anim.c: applyRootMomentum: the clip's step along the facing, no other motion, less its move
// along a way the grace turn found blocked.
void checkRootStep(const Fighter& fighter, Point before, RootSteps& steps) {
  const double moved = length(before, fighter.position);
  if (moved <= 0.0) {
    return;
  }
  if (fighter.shown.clip == Walk || fighter.shown.clip == WeakWalk) {
    if (fighter.blockedWays == 0) {
      CHECK(moved == doctest::Approx(30.0).epsilon(0.05));
    } else {
      CHECK(moved <= 30.5);
    }
    ++steps.walked;
  } else if (fighter.shown.clip == Hit) {
    CHECK(moved == doctest::Approx(20.0).epsilon(0.08));
    const std::int64_t along =
        (static_cast<std::int64_t>(fighter.position.x - before.x) * fighter.facing.x) +
        (static_cast<std::int64_t>(fighter.position.z - before.z) * fighter.facing.z);
    CHECK(along < 0);
    ++steps.pushed;
  } else {
    CHECK(fighter.shown.clip == HitFromBehind);
  }
}

} // namespace

TEST_CASE("a fighter with clips walks by its walk clip and a hit pushes it back by its hit clip") {
  RootSteps steps;
  for (const std::uint64_t seed : {1U, 2U, 3U}) {
    Battle battle = clippedBattle(clippedDuel(), seed);
    std::vector<Point> before = duelPositions(battle);
    while (!battle.finished() && battle.state().frame < 3000) {
      battle.step();
      for (FighterId id = 0; id < before.size(); ++id) {
        checkRootStep(battle.state().fighters[id], before[id], steps);
        before[id] = battle.state().fighters[id].position;
      }
    }
  }
  CHECK(steps.walked > 0);
  CHECK(steps.pushed > 0);
}

TEST_CASE("a fighter whose model moves no root on its walks walks at the rules' walk speed") {
  const std::int32_t speed = originalRules().timing.walkSpeed;
  Battle battle = startBattle(clippedDuel(), 1);
  FighterClips clips = madeUpClips();
  for (const std::int32_t walk : {Walk, WeakWalk}) {
    clips.at(walk) = {.steps = std::vector<RootStep>(12), .repeatFrom = 0, .rootless = true};
  }
  clips.at(Block).rootless = true;
  for (FighterId id = 0; id < battle.state().fighters.size(); ++id) {
    battle.setClips(id, clips);
  }
  const FighterClips& shown = *battle.state().fighters[PartnerId].clips;
  CHECK(shown.at(Walk).steps == std::vector<RootStep>(12, {.side = 0, .forward = speed}));
  CHECK(shown.at(WeakWalk).steps.front().forward == speed);
  CHECK(shown.at(Block).steps == std::vector<RootStep>(9));
  CHECK(shown.at(motion_test::Stance).steps == std::vector<RootStep>(1));

  const double apart = length(duelPositions(battle)[0], duelPositions(battle)[1]);
  while (!battle.finished() && battle.state().frame < 600 &&
         battle.state().fighters[PartnerId].shown.clip != Walk) {
    battle.step();
  }
  for (int frame = 0; frame < 10; ++frame) {
    battle.step();
  }
  CHECK(length(duelPositions(battle)[0], duelPositions(battle)[1]) < apart);
}

TEST_CASE("fighters face each other at the original's angles and walk its fixed-point steps") {
  // The forest fight of the oracle: the enemy at (243, 2565) looks at the partner at (272, 3129) at
  // 2081 (_atan's table), and its first walk steps of 30 and 20 end at z 2594 and 2614, as
  // RotMatrix's cosine (4091, not the 4096 of the vector over its integer length) and the rounding
  // down give them.
  BattleSetup setup = clippedDuel();
  setup.partner.position = {.x = 272, .z = -3129};
  setup.enemies.front().position = {.x = 243, .z = -2565};
  Battle battle = startBattle(std::move(setup), 1);
  const Facing enemy = battle.state().fighters[1].facing;
  CHECK(enemy.x == 207);
  CHECK(enemy.z == -4091);
  const Facing partner = battle.state().fighters[PartnerId].facing;
  CHECK(partner.x == -207);
  CHECK(partner.z == 4091);
  FighterClips clips = madeUpClips();
  clips.at(Walk) = {
      .steps = {RootStep{.side = 0, .forward = 30}, RootStep{.side = 0, .forward = 20}},
      .repeatFrom = 0};
  battle.setClips(1, clips);
  std::vector<std::int32_t> stops;
  Point before = battle.state().fighters[1].position;
  while (stops.size() < 2 && battle.state().frame < 200) {
    battle.step();
    const Point at = battle.state().fighters[1].position;
    if (at.z != before.z) {
      stops.push_back(-at.z);
    }
    before = at;
  }
  CHECK(stops == std::vector<std::int32_t>{2594, 2614});
}

TEST_CASE("a hit's step back stops short of the player, as entityCheckCollision tests it") {
  const TimingRules& timing = originalRules().timing;
  std::int32_t held = 0;
  for (const std::uint64_t seed : {1U, 2U, 3U, 4U}) {
    BattleSetup setup = clippedDuel();
    setup.partner.position = {.x = 0, .z = 0};
    setup.enemies.front().position = {.x = 0, .z = 300};
    setup.tamer = {.x = 0, .z = -350};
    // A long push back that would carry the partner far past the player.
    Battle battle = clippedBattle(std::move(setup), seed, {.hitFrames = 40, .hitStep = -25});
    const Point player = battle.state().tamer;
    const std::int64_t reach =
        battle.state().fighters[PartnerId].combatant.radius + timing.retreatRadius;
    const auto apart = [&](Point at) {
      return std::abs(at.x - player.x) > reach || std::abs(at.z - player.z) > reach;
    };
    Point before = battle.state().fighters[PartnerId].position;
    while (!battle.finished() && battle.state().frame < 3000) {
      battle.step();
      const Fighter& partner = battle.state().fighters[PartnerId];
      // A walk goes through the player; a hit's step never takes the partner's square onto the
      // player's (edges touching count).
      if (partner.shown.clip == Hit && apart(before)) {
        CHECK(apart(partner.position));
        held += partner.rootHeld ? 1 : 0;
      }
      before = partner.position;
    }
  }
  CHECK(held > 0);
}

TEST_CASE("a hit reaction lasts as long as its clip plays") {
  const auto span = [](std::size_t frames) {
    Battle battle = clippedBattle(clippedDuel(), 2, {.hitFrames = frames});
    const std::optional<std::int64_t> out =
        firstSpan(battle, EventKind::AttackHit, 1, Pose::HitReaction);
    REQUIRE(out.has_value());
    return *out;
  };
  CHECK(span(30) - span(10) == 20);
}

TEST_CASE("an attack lasts as long as its move's clip plays") {
  const auto span = [](std::size_t frames) {
    Battle battle = clippedBattle(clippedDuel(), 2, {.moveFrames = frames});
    const std::optional<std::int64_t> out =
        firstSpan(battle, EventKind::AttackStarted, 0, Pose::Attacking);
    REQUIRE(out.has_value());
    return *out;
  };
  CHECK(span(40) - span(25) == 15);
}

TEST_CASE("a shot flies until the move's effect touches its target") {
  for (const std::int32_t landing : {20, 33}) {
    FixedFlights flights{landing};
    BattleSetup setup = clippedDuel({"shot"}, {"shot"});
    setup.enemies.front().position = {.x = 0, .z = 650};
    Battle battle = clippedBattle(std::move(setup), 3);
    battle.setFlights(&flights);
    std::optional<AttackInFlight> first;
    std::int32_t release = 0;
    while (!first && !battle.finished() && battle.state().frame < 3000) {
      battle.step();
      for (const AttackInFlight& flying : battle.state().inFlight) {
        first = flying;
        release = battle.state().fighters[flying.attacker].attack->releaseFrame;
      }
    }
    REQUIRE(first.has_value());
    // battle_effect.c: the hit lands on the effect's frame, not after the distance at one speed
    // (the flight already ticked once on the frame it left).
    CHECK(first->framesLeft == landing - release - 1);
    REQUIRE_FALSE(flights.asked.empty());
    CHECK(flights.asked.front().move == "shot");
    CHECK(flights.asked.front().attacker == first->attacker);
    CHECK(flights.asked.front().defender == first->defender);
    CHECK(flights.asked.front().clip == std::optional{FirstMove});
  }
}
