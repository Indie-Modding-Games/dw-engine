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

// An open ground seen from above: a screen pixel is eight world units, x right and z down.
class OpenGround final : public BattleGround {
public:
  static constexpr std::int32_t UnitsPerPixel = 8;
  [[nodiscard]] std::optional<ScreenPoint> screenPointOf(Point ground,
                                                         std::int32_t height) const override {
    return ScreenPoint{.x = ground.x / UnitsPerPixel, .y = (ground.z - height) / UnitsPerPixel};
  }
  [[nodiscard]] bool blocksStep(Point /*from*/, Point /*to*/,
                                std::int32_t /*radius*/) const override {
    return false;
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

// Whether the enemy fought cautiously at any frame of the first `frames`.
bool everCautious(Battle& battle, std::int64_t frames) {
  bool cautious = false;
  while (!battle.finished() && battle.state().frame < frames) {
    battle.step();
    cautious = cautious || battle.state().fighters.at(1).chargeMode == ChargeMode::Cautious;
  }
  return cautious;
}

} // namespace

TEST_CASE("battle_main.c BTL_tickEnemyAI: an enemy whose body is off the screen's middle box is "
          "cautious") {
  // isOffScreen(out, 0xc8, 0xa0): more than 100 across or 80 down from the centre.
  for (const ScreenPoint body : {ScreenPoint{.x = 101, .y = 0}, ScreenPoint{.x = 0, .y = -81}}) {
    const BodyAtGround off{body};
    Battle battle = startBattle(duel(evenStats(3000, 300), evenStats(3000, 300)), 11);
    battle.setGround(&off);
    CHECK(everCautious(battle, 600));
  }
  const BodyAtGround edge{{.x = 100, .y = 80}};
  Battle battle = startBattle(duel(evenStats(3000, 300), evenStats(3000, 300)), 11);
  battle.setGround(&edge);
  CHECK_FALSE(everCautious(battle, 1980));
}

TEST_CASE("behind walls on every side the fighters only close in to strike, as the melee walk "
          "goes untested") {
  const WalledGround ground;
  for (const std::uint64_t seed : {3U, 8U}) {
    Battle battle = startBattle(duel(evenStats(400, 120), evenStats(400, 120)), seed);
    battle.setGround(&ground);
    std::vector<Point> before{battle.state().fighters[0].position,
                              battle.state().fighters[1].position};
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
  const OpenGround ground;
  const TimingRules& timing = originalRules().timing;
  const std::int32_t halfWidth = timing.combatAreaWidth / 2 * OpenGround::UnitsPerPixel;
  const std::int32_t halfHeight = timing.combatAreaHeight / 2 * OpenGround::UnitsPerPixel;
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
