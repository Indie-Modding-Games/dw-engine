#include <BattleBoostedMoves.hpp>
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

// How many draws `from` takes to reach `to` (both the original's generator).
int drawsBetween(dwe::ruleset::Random from, const dwe::ruleset::Random& to) {
  constexpr int Most = 1000;
  for (int draws = 0; draws < Most; ++draws) {
    if (from.state() == to.state()) {
      return draws;
    }
    static_cast<void>(from.next());
  }
  return -1;
}

using dwe::game::battle::HitParticles;

} // namespace

TEST_CASE("the original's sparks draw on the original's frames: a hit, then 43 frames") {
  // Recorded in the original (the Native Forest fight, a breakpoint on every rand() call): on frame
  // 87 the enemy's Spit Fire (1 invulnerable frame) hits the partner from the state 0x3E8E8486:
  // the hit roll 16, the turn roll 25, the damage roll 10 of 21, then the spark's 12 draws
  // (createParticleFX). After it the spark and the particles it leaves on the partner draw on
  // these frames (tickParticleFX, addEntityParticleFX, tickEntityParticleFX), nothing else draws,
  // and the partner's next pick on frame 130 rolls 47 of 65.
  const std::map<int, int> recorded{{87, 15}, {96, 3},   {98, 6},   {99, 2},   {101, 4},
                                    {102, 6}, {104, 10}, {105, 12}, {106, 12}, {107, 4},
                                    {109, 4}, {110, 6},  {113, 2},  {114, 6},  {117, 2}};
  dwe::ruleset::Random random = dwe::ruleset::Random::original(0x3E8E8486U);
  dwe::ruleset::Random before = random;
  CHECK(random.below(100) == 16);
  CHECK(random.below(100) == 25);
  CHECK(random.below(21) == 10);
  HitParticles sparks;
  sparks.spawn(random, HitParticles::Spark::Hit, 0, {}, 0, 1 + 0x10);
  for (int frame = 87; frame < 130; ++frame) {
    sparks.tick(random);
    const auto expected = recorded.find(frame);
    CAPTURE(frame);
    CHECK(drawsBetween(before, random) == (expected == recorded.end() ? 0 : expected->second));
    before = random;
  }
  CHECK(sparks.sparks() == 0);
  CHECK(sparks.fighterParticles() == 0);
  CHECK(random.below(65) == 47);
}

TEST_CASE("the original's block spark draws 8 as it starts and nothing after") {
  // Recorded: on frame 22 the enemy's Spit Fire misses the partner from the state 0xA42DBE4C (the
  // roll 64 over a chance of 42), the block's spark draws 8, and the next draws are the enemy's on
  // frame 69: charge mode 0 of 2 and its move, 29 of 120.
  dwe::ruleset::Random random = dwe::ruleset::Random::original(0xA42DBE4CU);
  CHECK(random.below(100) == 64);
  HitParticles sparks;
  dwe::ruleset::Random before = random;
  sparks.spawn(random, HitParticles::Spark::Block, 0, {}, 0, 0x11);
  CHECK(drawsBetween(before, random) == 8);
  before = random;
  for (int frame = 22; frame < 69; ++frame) {
    sparks.tick(random);
  }
  CHECK(drawsBetween(before, random) == 0);
  CHECK(sparks.sparks() == 0);
  CHECK(random.below(2) == 0);
  CHECK(random.below(120) == 29);
}

TEST_CASE("only 4 sparks roll at once; a spark the original never shows rolls and keeps no slot") {
  dwe::ruleset::Random random = dwe::ruleset::Random::original(1);
  HitParticles sparks;
  for (std::size_t spark = 0; spark < HitParticles::SparkSlots; ++spark) {
    sparks.spawn(random, HitParticles::Spark::Block, 0, {}, 0, 0x11);
  }
  dwe::ruleset::Random before = random;
  sparks.spawn(random, HitParticles::Spark::Hit, 0, {}, 0, 0x11);
  CHECK(drawsBetween(before, random) == 0);
  CHECK(sparks.sparks() == HitParticles::SparkSlots);
  HitParticles unseen;
  before = random;
  unseen.spawn(random, HitParticles::Spark::Hit, HitParticles::SparkKinds, {}, 0, 0x11);
  CHECK(drawsBetween(before, random) == 12);
  CHECK(unseen.sparks() == 0);
}

TEST_CASE("an effect's attacker particle draws its node, ticks on its own frame, then every 4th") {
  // efe.c: addEntityParticleFX draws the node (1), and its object comes after the effects'
  // engine, so tickEntityParticleFX runs it on the same frame: 12 % 4 == 0 draws 2. Then 2 more
  // when its timer reaches 8 and 4, and it ends at 0 without drawing.
  dwe::ruleset::Random random = dwe::ruleset::Random::original(1);
  HitParticles particles;
  dwe::ruleset::Random before = random;
  particles.attach(random, 0, 12);
  CHECK(drawsBetween(before, random) == 3);
  CHECK(particles.fighterParticles() == 1);
  for (int frame = 1; frame <= 12; ++frame) {
    before = random;
    particles.tick(random);
    CAPTURE(frame);
    CHECK(drawsBetween(before, random) == (frame == 4 || frame == 8 ? 2 : 0));
  }
  CHECK(particles.fighterParticles() == 0);
}

TEST_CASE("an effect's attacker particle draws nothing while the 20 fighter particles are taken") {
  dwe::ruleset::Random random = dwe::ruleset::Random::original(1);
  HitParticles particles;
  for (std::size_t particle = 0; particle < HitParticles::FighterParticleSlots; ++particle) {
    particles.attach(random, 0, 0x30);
  }
  CHECK(particles.fighterParticles() == HitParticles::FighterParticleSlots);
  const dwe::ruleset::Random before = random;
  particles.attach(random, 0, 12);
  CHECK(drawsBetween(before, random) == 0);
}

TEST_CASE("a hit's spark keeps the original's spreads, frames and fighter particle nodes") {
  // Measured in the original (the Native Forest fight, vblank 28040): BTL_startHitAnimation calls
  // createParticleFX(kind 1, count 1, (621, -85, 3464), the partner, 0x11) from the state
  // 0x9AAB7223, which leaves PARTICLE_FX_DATA[0] with timer 22, endFrame 21 and these spreads.
  dwe::ruleset::Random random = dwe::ruleset::Random::original(0x9AAB7223U);
  HitParticles sparks;
  sparks.spawn(random, HitParticles::Spark::Hit, 1, {621, -85, 3464}, 0, 0x11);
  REQUIRE(sparks.sparkSlots()[0].has_value());
  const HitParticles::SparkFx& spark = *sparks.sparkSlots()[0];
  CHECK(spark.state == 0);
  CHECK(spark.timer == 22);
  CHECK(spark.endFrame == 21);
  CHECK(spark.position == HitParticles::Vec3{621, -85, 3464});
  using Row = std::array<std::int32_t, 3>;
  CHECK(spark.spread[0] == Row{-44, -35, 81});
  CHECK(spark.spread[1] == Row{80, -53, -45});
  CHECK(spark.spread[2] == Row{8, 34, 41});
  CHECK(spark.spread[3] == Row{403, 405, 393});
  // Its first fighter particle (vblank 28067) rolls from the state 0x3EDD2D77 on the partner's
  // 22 nodes: ENTITY_PARTICLE_FX_DATA[0] sits on node 11 with timer 22.
  dwe::ruleset::Random node = dwe::ruleset::Random::original(0x3EDD2D77U);
  HitParticles particles;
  particles.setNodeCounts({22});
  particles.attach(node, 0, 22);
  REQUIRE(particles.fighterParticleSlots()[0].has_value());
  CHECK(particles.fighterParticleSlots()[0]->node == 11);
}

TEST_CASE("a hit's spark puffs its clouds around the fighter's feet over its last 4 frames") {
  // tickParticleFX: endFrame 3, 2, 1 and 0 leave endFrame + 2 clouds each (5 + 4 + 3 + 2), each at
  // the fighter's radius plus up to half of it from where it stands; they last 14 frames.
  dwe::ruleset::Random random = dwe::ruleset::Random::original(1);
  std::vector<dwe::game::battle::Fighter> fighters(1);
  fighters[0].position = {.x = 500, .z = -3000};
  fighters[0].combatant.radius = 100;
  HitParticles sparks;
  sparks.spawn(random, HitParticles::Spark::Hit, 0, {}, 0, 0x11);
  std::size_t most = 0;
  for (int frame = 0; frame < 60; ++frame) {
    sparks.tick(random, fighters);
    most = std::max(most, sparks.clouds().size());
    for (const HitParticles::Cloud& cloud : sparks.clouds()) {
      const double dx = cloud.x - 500;
      const double dz = cloud.z - 3000;
      const double distance = std::sqrt((dx * dx) + (dz * dz));
      CHECK(distance >= 98.0);
      CHECK(distance <= 152.0);
    }
  }
  CHECK(most == 14);
  CHECK(sparks.empty());
}

TEST_CASE("with the original's rolls a hit draws its spark after the damage roll, a block before") {
  // battle_main.c: BTL_tickAttackHits: a hit rolls its damage, then BTL_handleHitReaction starts
  // the spark (12 draws); a block starts its spark (8 draws) before the blocked melee damage roll.
  const auto attackOnEnemy = [](bool blocking, bool sparks) {
    Bench bench{duel(evenStats(500, 200), evenStats(500, 200))};
    bench.random = dwe::ruleset::Random::original(0x3E8E8486U);
    bench.fighter(1).combatant.level = blocking ? 4 : 1;
    bench.fighter(1).blocking = blocking;
    bench.fighter(1).incoming.push_back({.attacker = PartnerId,
                                         .defender = 1,
                                         .move = Bench::move("punch"),
                                         .origin = bench.fighter(PartnerId).position,
                                         .framesLeft = 0,
                                         .age = std::nullopt,
                                         .clip = std::nullopt,
                                         .hitPoint = std::nullopt,
                                         .touch = std::nullopt,
                                         .facingTarget = {},
                                         .aim = std::nullopt,
                                         .laterContacts = {},
                                         .contacted = false,
                                         .committed = std::nullopt});
    BattleContext context = sparks ? bench.originalContext() : bench.context();
    tickAttackHits(context);
    return std::pair{bench.random, bench.fighter(1).pendingDamage};
  };
  const dwe::ruleset::Random start = dwe::ruleset::Random::original(0x3E8E8486U);
  const auto [hitWith, hitDamageWith] = attackOnEnemy(false, true);
  const auto [hitWithout, hitDamageWithout] = attackOnEnemy(false, false);
  CHECK(hitDamageWith > 0);
  CHECK(hitDamageWith == hitDamageWithout);
  CHECK(drawsBetween(start, hitWith) == drawsBetween(start, hitWithout) + 12);
  const auto [blockWith, blockDamageWith] = attackOnEnemy(true, true);
  const auto [blockWithout, blockDamageWithout] = attackOnEnemy(true, false);
  CHECK(blockDamageWith > 0);
  CHECK(drawsBetween(start, blockWith) == drawsBetween(start, blockWithout) + 8);
}

TEST_CASE("without the original's rolls a battle's sparks roll their own") {
  const BattleSetup setup = duel(evenStats(300, 150), evenStats(300, 150), {"punch"}, {"punch"});
  Battle plain = startBattle(setup, 99);
  CHECK(plain.originalRolls() == nullptr);
  Battle original = startBattle(setup, 99);
  original.useOriginalRolls(0x5CF299CBU);
  CHECK(original.originalRolls() != nullptr);
}
