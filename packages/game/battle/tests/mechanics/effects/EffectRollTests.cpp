#include <BattleFlights.hpp>
#include <CoreOriginalMath.hpp>
#include <CoreYaml.hpp>
#include <EffectRunner.hpp>
#include <EffectScript.hpp>
#include <RulesetRandom.hpp>
#include <TestSupportUserAssets.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "EffectTestSupport.hpp"

using dwe::assets::EffectScript;
using dwe::game::battle::EffectRunner;
using dwe::game::battle::effect_tests::RecordingSounds;

TEST_CASE("with the battle's rolls an effect's random load takes one of the battle's draws") {
  // The original's effect scripts draw from the game's one rand() (efe.c: load_random), so with
  // the original's rolls the effects take their numbers from the battle's generator.
  constexpr std::string_view RandomEffectYaml = R"(move: "made_up_dice"
header:
  sub_effect_count: 1
)";
  constexpr std::string_view RandomScriptYaml = R"(start_script:
- label: "start"
  at: "0x0100"
  op: load_random
- at: "0x0110"
  op: return
init_script:
- label: "init"
  at: "0x0120"
  op: stop
)";
  const auto effect = dwe::core::parseYaml(RandomEffectYaml);
  const auto script = dwe::core::parseYaml(RandomScriptYaml);
  REQUIRE(effect.has_value());
  REQUIRE(script.has_value());
  auto read = dwe::assets::readEffectScript(*effect, *script);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));

  RecordingSounds sounds;
  EffectRunner runner{sounds};
  dwe::ruleset::Random rolls = dwe::ruleset::Random::original(0x5CF299CBU);
  runner.useRolls(&rolls);
  runner.start(runner.load(*read));
  dwe::ruleset::Random expected = dwe::ruleset::Random::original(0x5CF299CBU);
  static_cast<void>(expected.next());
  CHECK(rolls.state() == expected.state());

  EffectRunner own{sounds};
  dwe::ruleset::Random untouched = dwe::ruleset::Random::original(0x5CF299CBU);
  own.start(own.load(*read));
  CHECK(untouched.state() == dwe::ruleset::Random::original(0x5CF299CBU).state());
}

TEST_CASE("with the battle's particles an effect's attacker particle takes one and its draws") {
  // battle_effect.c: BTL_addSourceEntityParticleFX (static_elect, every frame until it hits).
  constexpr std::string_view SparkEffectYaml = R"(move: "made_up_spark"
header:
  sub_effect_count: 1
)";
  constexpr std::string_view SparkScriptYaml = R"(start_script:
- label: "start"
  at: "0x0100"
  op: spawn
  count: 1
  table: "base+0x0010"
  stride: 28
  ordinal: 0
- at: "0x0102"
  op: push_immediate
  value: 12
- at: "0x0106"
  op: sub
  sub: add_source_particles
  args:
    timer: 12
- at: "0x0108"
  op: return
init_script:
- label: "init"
  at: "0x0120"
  op: stop
data:
- at: "0x0010"
  kind: instances
  count: 1
  stride: 28
  free: true
)";
  const auto effect = dwe::core::parseYaml(SparkEffectYaml);
  const auto script = dwe::core::parseYaml(SparkScriptYaml);
  REQUIRE(effect.has_value());
  REQUIRE(script.has_value());
  auto read = dwe::assets::readEffectScript(*effect, *script);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));

  RecordingSounds sounds;
  EffectRunner runner{sounds};
  dwe::ruleset::Random rolls = dwe::ruleset::Random::original(0x5CF299CBU);
  dwe::game::battle::HitParticles particles;
  runner.useRolls(&rolls, &particles);
  runner.start(runner.load(*read), 0, 1);
  // The node's draw, then the particle's first tick (12 % 4 == 0): bone and offset.
  dwe::ruleset::Random expected = dwe::ruleset::Random::original(0x5CF299CBU);
  for (int draw = 0; draw < 3; ++draw) {
    static_cast<void>(expected.next());
  }
  CHECK(rolls.state() == expected.state());
  CHECK(particles.fighterParticles() == 1);
  CHECK(particles.fighterParticleSlots()[0]->fighter == 0);

  // Without the original's rolls the particle rolls the particles' own: the battle's are left.
  EffectRunner own{sounds};
  dwe::game::battle::HitParticles ownParticles;
  own.useRolls(nullptr, &ownParticles);
  own.start(own.load(*read), 0, 1);
  CHECK(ownParticles.fighterParticles() == 1);

  // Without the battle's particles nothing is put on the attacker.
  EffectRunner none{sounds};
  dwe::ruleset::Random untouched = dwe::ruleset::Random::original(0x5CF299CBU);
  none.useRolls(&untouched);
  none.start(none.load(*read), 0, 1);
  CHECK(untouched.state() == dwe::ruleset::Random::original(0x5CF299CBU).state());
}

TEST_CASE("a bone's matrix adds up its chain in the console's fixed point, as the original does") {
  using dwe::game::battle::BonePose;
  // Agumon's bones 1 to 4 holding Spit Fire's breath (clip 46 from its frame 10), read from the
  // original's PositionData; the matrices calculateBoneMatrix gave for bone 4 at two places.
  const std::vector<BonePose> chain{
      {.rotation = {.x = 0, .y = -1024, .z = 0}, .location = {.x = 0, .y = -110, .z = -50}},
      {.rotation = {.x = 0, .y = 0, .z = -1702}, .location = {.x = 5, .y = 0, .z = 0}},
      {.rotation = {.x = 0, .y = 0, .z = 255}, .location = {.x = 34, .y = 0, .z = 0}},
      {.rotation = {.x = 0, .y = 0, .z = -1334}, .location = {.x = 50, .y = 0, .z = 0}}};
  dwe::game::battle::EffectBody place;
  place.location = {.x = 278, .y = 0, .z = 3113};
  place.rotationY = 44;
  const dwe::game::battle::EffectMatrix facingDown = dwe::game::battle::boneMatrix(place, chain);
  // Exact maths puts it at (270.96, -167.05, 3008.70).
  CHECK(facingDown.t == dwe::game::battle::EffectVector{.x = 269, .y = -168, .z = 3006});
  CHECK(facingDown.m[0] == std::array{-118, -250, -4087});
  CHECK(facingDown.m[1] == std::array{3695, -1769, 0});
  CHECK(facingDown.m[2] == std::array{-1764, -3688, 276});

  place.location = {.x = 421, .y = 0, .z = 3418};
  place.rotationY = 871;
  const dwe::game::battle::EffectMatrix facingLeft = dwe::game::battle::boneMatrix(place, chain);
  CHECK(facingLeft.t == dwe::game::battle::EffectVector{.x = 317, .y = -168, .z = 3392});
  CHECK(facingLeft.m[0] == std::array{-1720, -3595, -953});
  CHECK(facingLeft.m[2] == std::array{-411, -861, 3984});
}
