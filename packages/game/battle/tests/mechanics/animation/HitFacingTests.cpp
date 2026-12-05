#include <Battle.hpp>
#include <BattleFlights.hpp>
#include <BattleGround.hpp>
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

namespace {

// Whether the first fighter hit or blocking faces along the line to `point(battle, event)`: toward
// it, or away from it for a hit from behind; nothing when no hit lands.
template <typename PointOf>
std::optional<bool> turnsToward(Battle& battle, PointOf point) {
  while (!battle.finished() && battle.state().frame < 3000) {
    const BattleEvents events = battle.step();
    for (const BattleEvent& event : events) {
      if (event.kind != EventKind::AttackHit && event.kind != EventKind::AttackBlocked) {
        continue;
      }
      const Fighter& defender = battle.state().fighters.at(event.fighter);
      const Point to = point(battle, event);
      const auto dx = static_cast<double>(to.x - defender.position.x);
      const auto dz = static_cast<double>(to.z - defender.position.z);
      const double cross = (defender.facing.x * dz) - (defender.facing.z * dx);
      return std::abs(cross / (std::hypot(dx, dz) * FacingScale)) < 0.01;
    }
  }
  return std::nullopt;
}

} // namespace

TEST_CASE("a fighter hit or blocking turns to the point where the effect touched it") {
  // battle_main.c: BTL_handleHitReaction faces the attack object's position (a box check's
  // instance, BTL_applyBoxAttackHit), and a block looks at it (entityLookAtLocation); in the forest
  // fight the Spit Fire touches at (256, 2987) and the partner turns from 33 to 72.
  const Point point{.x = 400, .z = 300};
  FixedFlights flights{10, point};
  Battle battle = clippedBattle(farShots(), 3);
  flights.setBattle(battle);
  battle.setFlights(&flights);
  CHECK(turnsToward(battle, [&](const Battle&, const BattleEvent&) { return point; }) ==
        std::optional{true});
}

TEST_CASE("a fighter a line or radius check hit turns to its attacker where it stands then") {
  // BTL_calculateAttackHitPosition puts the hit on the defender's body toward the source as the
  // check runs: Sonic Jab turns the partner to the enemy (yaw 860 on frame 221).
  ShiftingFlights flights{10, 10};
  Battle battle = clippedBattle(farShots(), 3);
  battle.setFlights(&flights);
  CHECK(turnsToward(battle, [](const Battle& fight, const BattleEvent& event) {
          return fight.state().fighters.at(*event.other).position;
        }) == std::optional{true});
}

TEST_CASE("an effect that faces its target turns its attacker to it on those frames") {
  // BTL_faceTargetEntity: Spit Fire's tick script turns its attacker to the defender every tick
  // until its counter reaches 11, whatever moved meanwhile. Here the partner's move steps it
  // sideways.
  const auto facingEnemy = [](std::int32_t facingFrames) {
    FacingFlights flights{40, facingFrames};
    Battle battle = clippedBattle(farShots(), 3);
    FighterClips clips = madeUpClips();
    clips.at(FirstMove) = {.steps = std::vector<RootStep>(40, {.side = 25, .forward = 0}),
                           .repeatFrom = std::nullopt};
    battle.setClips(PartnerId, clips);
    battle.setFlights(&flights);
    std::vector<bool> facing;
    while (!battle.finished() && battle.state().frame < 600) {
      battle.step();
      const auto& fighters = battle.state().fighters;
      const bool turning =
          std::ranges::any_of(battle.state().inFlight, [](const AttackInFlight& a) {
            return a.attacker == PartnerId && a.age && *a.age >= 2 && *a.age <= 30;
          });
      if (!turning || fighters[PartnerId].shown.clip != FirstMove) {
        continue;
      }
      const Point from = fighters[PartnerId].position;
      const Point to = fighters[1].position;
      const auto dx = static_cast<double>(to.x - from.x);
      const auto dz = static_cast<double>(to.z - from.z);
      const Facing turned = fighters[PartnerId].facing;
      const double cross = (turned.x * dz) - (turned.z * dx);
      const double dot = (turned.x * dx) + (turned.z * dz);
      // Its facing comes from the original's tables: within a few thousandths of the line.
      facing.push_back(dot > 0 && std::abs(cross / (std::hypot(dx, dz) * FacingScale)) < 0.005);
    }
    return facing;
  };
  const std::vector<bool> facing = facingEnemy(30);
  REQUIRE(facing.size() > 10);
  CHECK(std::ranges::all_of(facing, std::identity{}));
  // Turned on its first probe frame only, it walks off the line.
  CHECK(std::ranges::none_of(facingEnemy(1), std::identity{}));
}

TEST_CASE("a melee approach its target blocks keeps the facing it had") {
  // BTL_tickMeleeAttack looks at its target, steps and tests the next step; blocked by its target,
  // it puts its facing back: in the forest fight the enemy's last step, frame 140, keeps 2091 and
  // only its move, the frame after, looks at the partner (2092). Here the partner slides sideways.
  FacingFlights flights{40, 0};
  Battle battle = clippedBattle(clippedDuel({"shot"}, {"punch"}), 3);
  FighterClips clips = madeUpClips();
  clips.at(FirstMove) = {.steps = std::vector<RootStep>(40, {.side = 25, .forward = 0}),
                         .repeatFrom = std::nullopt};
  battle.setClips(PartnerId, clips);
  battle.setFlights(&flights);
  struct Frame {
    std::int32_t clip = 0;
    Facing facing;
    Point partner;
  };
  std::vector<Frame> frames;
  while (!battle.finished() && battle.state().frame < 1000) {
    battle.step();
    const Fighter& enemy = battle.state().fighters[1];
    frames.push_back({.clip = enemy.shown.clip,
                      .facing = enemy.facing,
                      .partner = battle.state().fighters[PartnerId].position});
  }
  std::int32_t lastSteps = 0;
  std::int32_t kept = 0;
  for (std::size_t i = 1; i + 1 < frames.size(); ++i) {
    if (frames[i].clip == Walk && frames[i + 1].clip == FirstMove &&
        frames[i].partner != frames[i - 1].partner) {
      ++lastSteps;
      kept += frames[i].facing.x == frames[i - 1].facing.x &&
                      frames[i].facing.z == frames[i - 1].facing.z
                  ? 1
                  : 0;
    }
  }
  REQUIRE(lastSteps > 0);
  CHECK(kept == lastSteps);
}

TEST_CASE("a line or radius check hits the body toward its source, at the original's angle") {
  // The forest fight's Sonic Jab, frame 221: the partner at (738, 3494) looked at the enemy at
  // (295, 3381) at 861, and the hit on its body (radius 120) toward the enemy, at (621, 3464),
  // turns it to 860 (BTL_calculateAttackHitPosition, then BTL_handleHitReaction's _atan).
  BattleSetup setup = clippedDuel({"shot"}, {"shot"});
  setup.partner.position = {.x = 738, .z = -3494};
  setup.enemies.front().position = {.x = 295, .z = -3381};
  ShiftingFlights flights{10, 10};
  Battle battle = clippedBattle(std::move(setup), 3);
  battle.setFlights(&flights);
  std::optional<Facing> turned;
  while (!turned && !battle.finished() && battle.state().frame < 3000) {
    for (const BattleEvent& event : battle.step()) {
      if (event.kind == EventKind::AttackHit && event.fighter == PartnerId) {
        turned = battle.state().fighters[PartnerId].facing;
      }
    }
  }
  REQUIRE(turned.has_value());
  CHECK(turned->x == -3967);
  CHECK(turned->z == 1020);
}

namespace {

// A ground with no walls, seen from straight above: 8 units a pixel, the lift up the screen.
class AreaGround final : public BattleGround {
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

} // namespace

// map.c: collisionGrace turns a blocked fighter at most 0x50 a frame toward the first free way and
// marks the ways it found blocked (animFlag bits 3 to 6); anim.c: applyRootMomentum drops the move
// along them, so the walk slides along the edge instead of leaning out of the combat area. Without
// that, these battles took a fighter's body up to 247 units (31 pixels) past the area.
TEST_CASE("a fighter turning away from the combat area's edge does not walk out along it") {
  const AreaGround ground;
  const TimingRules& timing = originalRules().timing;
  const std::int32_t halfWidth = timing.combatAreaWidth / 2 * AreaGround::UnitsPerPixel;
  const std::int32_t halfHeight = timing.combatAreaHeight / 2 * AreaGround::UnitsPerPixel;
  std::int32_t worst = 0;
  for (std::uint64_t seed = 1; seed <= 6; ++seed) {
    Battle battle = clippedBattle(clippedDuel(), seed, {.hitFrames = 12, .hitStep = -40});
    battle.setGround(&ground);
    while (!battle.finished() && battle.state().frame < 3000) {
      battle.step();
      for (const Fighter& fighter : battle.state().fighters) {
        // The corners the step test projects: the near ones, on the ground and lifted.
        const std::int32_t radius = fighter.combatant.radius;
        const std::int32_t near = fighter.position.z - radius;
        worst = std::max({worst, std::abs(fighter.position.x) + radius - halfWidth,
                          near - halfHeight, timing.combatAreaCornerHeight - near - halfHeight});
      }
    }
  }
  // At most a walk step and a hit's push of the made-up clips (30 and 40) past it.
  CHECK(worst <= 70);
}

namespace {

// A made-up flight: every move touches its defender on frame 10 and, when `bystanders`, every other
// fighter on its way on frame 12.
class BystanderFlights final : public AttackFlights {
public:
  explicit BystanderFlights(bool bystanders) : bystanders_(bystanders) {}

  [[nodiscard]] std::optional<EffectLanding>
  landing(std::string_view /*move*/, FighterId /*attacker*/, FighterId /*defender*/,
          std::optional<std::int32_t> /*clip*/) const override {
    return EffectLanding{.frame = 10,
                         .at = std::nullopt,
                         .touch = std::nullopt,
                         .facingTarget = {},
                         .laterContacts = {},
                         .committed = std::nullopt};
  }
  [[nodiscard]] std::optional<EffectLanding>
  landingOn(std::string_view /*move*/, FighterId /*attacker*/, FighterId /*aim*/,
            FighterId /*bystander*/, std::optional<std::int32_t> /*clip*/) const override {
    if (!bystanders_) {
      return std::nullopt;
    }
    return EffectLanding{.frame = 12,
                         .at = std::nullopt,
                         .touch = std::nullopt,
                         .facingTarget = {},
                         .laterContacts = {},
                         .committed = std::nullopt};
  }

private:
  bool bystanders_;
};

// Whether an enemy's attack lands on another enemy before the battle ends.
bool enemyHitsEnemy(bool bystanders) {
  BystanderFlights flights{bystanders};
  BattleSetup setup = farShots();
  setup.enemies.push_back(setup.enemies.front());
  setup.enemies.back().position = {.x = 0, .z = 350};
  Battle battle = clippedBattle(std::move(setup), 3);
  battle.setFlights(&flights);
  while (!battle.finished() && battle.state().frame < 3000) {
    for (const BattleEvent& event : battle.step()) {
      if (event.kind == EventKind::AttackLanded && event.fighter != PartnerId &&
          event.other.has_value() && *event.other != PartnerId) {
        return true;
      }
    }
  }
  return false;
}

} // namespace

TEST_CASE("an effect hits every fighter it touches but its source, the attacker's allies too") {
  // battle_effect.c: BTL_applyRadiusAttackHit and BTL_applyLineAttackHit (aabb.c:
  // findAABBHitEntity) check every entity but the effect's source: an enemy's blast aimed at the
  // partner also hits the other enemies it reaches.
  CHECK(enemyHitsEnemy(true));
  // Without an effect that tells, an attack reaches its targets alone.
  CHECK_FALSE(enemyHitsEnemy(false));
}
