#include <BattleBoostedMoves.hpp>
#include <BattleGround.hpp>
#include <BattleJoining.hpp>
#include <BattleSimulation.hpp>
#include <BattleTextKeys.hpp>
#include <HitParticles.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "../TopDownGround.hpp"
#include "../bench.hpp"
#include "../fixture.hpp"
#include "classic/classic.hpp"
#include "core/aftermath.hpp"
#include "mechanics/animation/animation.hpp"
#include "mechanics/attacks/attacks.hpp"
#include "mechanics/decisions/usability.hpp"
#include "mechanics/movement/movement.hpp"
#include "mechanics/player/player.hpp"
#include "mechanics/status/status.hpp"

using namespace battle_test;

namespace {

// A ground whose map stops every step.
class WalledGround final : public BattleGround {
public:
  [[nodiscard]] std::optional<ScreenPoint> screenPointOf(Point /*ground*/,
                                                         std::int32_t /*height*/) const override {
    return ScreenPoint{};
  }
  [[nodiscard]] bool blocksStep(Point /*from*/, Point /*to*/,
                                std::int32_t /*radius*/) const override {
    return true;
  }
};

// An open ground that draws every fighter's body at one point of the screen.
class BodyAtGround final : public BattleGround {
public:
  explicit BodyAtGround(ScreenPoint body) : body_(body) {}
  [[nodiscard]] std::optional<ScreenPoint> screenPointOf(Point /*ground*/,
                                                         std::int32_t /*height*/) const override {
    return ScreenPoint{};
  }
  [[nodiscard]] bool blocksStep(Point /*from*/, Point /*to*/,
                                std::int32_t /*radius*/) const override {
    return false;
  }
  [[nodiscard]] std::optional<ScreenPoint> fighterNodeOnScreen(std::size_t /*fighter*/,
                                                               std::uint32_t node) const override {
    CHECK(node == 1);
    return body_;
  }

private:
  ScreenPoint body_;
};

} // namespace

TEST_CASE("battle_main.c BTL_tickEnemyAI: an enemy whose body is off the screen's middle box is "
          "cautious") {
  // isOffScreen(out, 0xc8, 0xa0): more than 100 across or 80 down from the centre.
  for (const ScreenPoint body : {ScreenPoint{.x = 101, .y = 0}, ScreenPoint{.x = 0, .y = -81}}) {
    const BodyAtGround off{body};
    Battle battle = startBattle(duel(evenStats(3000, 300), evenStats(3000, 300)), 11);
    battle.setGround(&off);
    CHECK(enemyEverCautious(battle, 600));
  }
  const BodyAtGround edge{{.x = 100, .y = 80}};
  Battle battle = startBattle(duel(evenStats(3000, 300), evenStats(3000, 300)), 11);
  battle.setGround(&edge);
  CHECK_FALSE(enemyEverCautious(battle, 1980));
}

TEST_CASE("behind walls on every side the fighters only close in to strike, as the melee walk "
          "goes untested") {
  const WalledGround ground;
  for (const std::uint64_t seed : {3U, 8U}) {
    Battle battle = startBattle(duel(evenStats(400, 120), evenStats(400, 120)), seed);
    battle.setGround(&ground);
    std::vector<Point> before = duelPositions(battle);
    while (!battle.finished() && battle.state().frame < 4000) {
      battle.step();
      for (std::size_t id = 0; id < before.size(); ++id) {
        const Fighter& fighter = battle.state().fighters[id];
        const Point other = battle.state().fighters[1 - id].position;
        if (fighter.position != before[id]) {
          CHECK(distanceSquared(fighter.position, other) <= distanceSquared(before[id], other));
        }
        before[id] = fighter.position;
      }
    }
  }
}

TEST_CASE("no fighter walks out of the combat area, a rectangle of the screen") {
  const TopDownGround ground;
  const TimingRules& timing = originalRules().timing;
  const std::int32_t halfWidth = timing.combatAreaWidth / 2 * TopDownGround::UnitsPerPixel;
  const std::int32_t halfHeight = timing.combatAreaHeight / 2 * TopDownGround::UnitsPerPixel;
  for (const std::uint64_t seed : {1U, 5U, 9U}) {
    BattleSetup setup = duel(evenStats(400, 120), evenStats(400, 120), {"punch"}, {"punch"});
    Battle battle = startBattle(setup, seed);
    battle.setGround(&ground);
    while (!battle.finished() && battle.state().frame < 4000) {
      battle.step();
      for (const Fighter& fighter : battle.state().fighters) {
        const std::int32_t slack = fighter.combatant.radius + timing.walkSpeed;
        CHECK(std::abs(fighter.position.x) <= halfWidth + slack);
        CHECK(fighter.position.z <= halfHeight + slack);
        CHECK(fighter.position.z >= -halfHeight - slack);
      }
    }
  }
}

TEST_CASE("a fighter's step test lets its held root step go again, as entityCheckCollision does") {
  Bench bench{duel(evenStats(500, 200), evenStats(500, 200))};
  BattleContext context = bench.context();
  // map.c: entityCheckCollision clears animFlag bit 1 before it looks: a fighter whose last step
  // was held walks on the frame it finds its way free again.
  bench.fighter(PartnerId).rootHeld = true;
  walkToward(context, PartnerId, bench.fighter(1).position);
  CHECK_FALSE(bench.fighter(PartnerId).rootHeld);
  bench.fighter(1).rootHeld = true;
  backAwayFrom(context, 1, PartnerId);
  CHECK_FALSE(bench.fighter(1).rootHeld);
}

TEST_CASE("a step too short to move a pixel still leaves the combat area (#595)") {
  const TopDownGround ground;
  const TimingRules& timing = originalRules().timing;
  const auto leaves = [&](Point from, Point to) {
    return leavesScreenArea(ground, timing, from, to, 0, timing.combatAreaWidth,
                            timing.combatAreaHeight);
  };
  const std::int32_t top = -(timing.combatAreaHeight / 2 * TopDownGround::UnitsPerPixel) - 8;
  CHECK(leaves({.x = 0, .z = top}, {.x = 0, .z = top - 2}));
  CHECK_FALSE(leaves({.x = 0, .z = top - 2}, {.x = 0, .z = top}));
  CHECK_FALSE(leaves({.x = 0, .z = 0}, {.x = 0, .z = -2}));
}

TEST_CASE("a fighter out of the picture comes back into it (#595)") {
  const TopDownGround ground;
  BattleSetup setup = duel(evenStats(3000, 50), evenStats(3000, 50));
  setup.enemies.push_back(fighterWith("far", evenStats(3000, 50), {"punch"}, {.x = 0, .z = -4000}));
  Battle battle = startBattle(setup, 3);
  battle.setGround(&ground);
  const auto feet = [&] { return ground.screenPointOf(battle.state().fighters[2].position, 0); };
  REQUIRE(feet()->y < -120);
  for (int frame = 0; frame < 200; ++frame) {
    battle.step();
  }
  CHECK(feet()->y >= -120);
}
