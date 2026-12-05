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
using dwe::game::battle::effect_tests::extractedEffect;
using dwe::game::battle::effect_tests::madeUpScript;
using dwe::game::battle::effect_tests::Recorded;
using dwe::game::battle::effect_tests::RecordingSounds;
using dwe::game::battle::effect_tests::TwoFighters;

namespace {

// A made-up cloud: each frame it runs through the targets and sounds 7 on every one it has not hit
// yet, the way Poison Powder does (select_next_target, is_target_unhit, hit_target).
constexpr std::string_view TargetLoopEffectYaml = R"(move: "made_up_cloud"
header:
  sub_effect_count: 1
)";
constexpr std::string_view TargetLoopScriptYaml = R"(start_script:
- label: "start"
  at: "0x0100"
  op: spawn
  count: 1
  table: "base+0x0010"
  stride: 8
  ordinal: 0
- at: "0x0110"
  op: push_address
  address: "base+0x0200"
- at: "0x0120"
  op: push_address
  address: "base+0x0300"
- at: "0x0130"
  op: sub
  sub: set_sub_effect_scripts
  args:
    tick_script: "l_0200"
    render_script: "l_0300"
- at: "0x0140"
  op: return
- label: "l_0200"
  at: "0x0200"
  op: push_address
  address: "base+0x0000"
- at: "0x0210"
  op: sub
  sub: select_next_target
  args:
    index: "&base+0x0000"
- at: "0x0220"
  op: load_immediate
  value: 0
- at: "0x0230"
  op: branch_if
  variable: "base+0x0000"
  width: 4
  comparison: less
  target: "l_0300"
- at: "0x0240"
  op: push_address
  address: "base+0x0000"
- at: "0x0250"
  op: sub
  sub: is_target_unhit
  args:
    out: "&base+0x0000"
- at: "0x0260"
  op: load_immediate
  value: 0
- at: "0x0270"
  op: branch_if
  variable: "base+0x0000"
  width: 4
  comparison: equal
  target: "l_0200"
- at: "0x0280"
  op: push_immediate
  value: 7
- at: "0x0290"
  op: sub
  sub: play_sound
  args:
    sound: 7
- at: "0x02a0"
  op: sub
  sub: hit_target
- at: "0x02b0"
  op: jump
  target: "l_0200"
- label: "l_0300"
  at: "0x0300"
  op: return
init_script:
- label: "init"
  at: "0x0310"
  op: stop
data:
- at: "0x0000"
  kind: variable
  width: 4
  value: 0
- at: "0x0010"
  kind: instances
  count: 1
  stride: 8
  free: true
)";

// A made-up quake: on its first frame it runs through the targets and calls a routine that spawns
// a rock (sound 9) at each one, the way Tremar does (select_next_target, call, spawn).
constexpr std::string_view SpawningLoopEffectYaml = R"(move: "made_up_quake"
header:
  sub_effect_count: 6
)";
constexpr std::string_view SpawningLoopScriptYaml = R"(start_script:
- label: "start"
  at: "0x0100"
  op: spawn
  count: 1
  table: "base+0x0010"
  stride: 8
  ordinal: 0
- at: "0x0110"
  op: push_address
  address: "base+0x0200"
- at: "0x0120"
  op: push_address
  address: "base+0x0300"
- at: "0x0130"
  op: sub
  sub: set_sub_effect_scripts
  args:
    tick_script: "l_0200"
    render_script: "l_0300"
- at: "0x0140"
  op: return
- label: "l_0200"
  at: "0x0200"
  op: push_address
  address: "base+0x0000"
- at: "0x0210"
  op: sub
  sub: select_next_target
  args:
    index: "&base+0x0000"
- at: "0x0220"
  op: load_immediate
  value: 0
- at: "0x0230"
  op: branch_if
  variable: "base+0x0000"
  width: 4
  comparison: less
  target: "l_0300"
- at: "0x0240"
  op: call
  target: "l_0400"
- at: "0x0250"
  op: jump
  target: "l_0200"
- label: "l_0300"
  at: "0x0300"
  op: return
- label: "l_0400"
  at: "0x0400"
  op: spawn
  count: 4
  table: "base+0x0020"
  stride: 8
  ordinal: 1
- at: "0x0410"
  op: push_address
  address: "base+0x0300"
- at: "0x0420"
  op: push_address
  address: "base+0x0300"
- at: "0x0430"
  op: sub
  sub: set_sub_effect_scripts
  args:
    tick_script: "l_0300"
    render_script: "l_0300"
- at: "0x0440"
  op: push_immediate
  value: 9
- at: "0x0450"
  op: sub
  sub: play_sound
  args:
    sound: 9
- at: "0x0460"
  op: return
init_script:
- label: "init"
  at: "0x0470"
  op: stop
data:
- at: "0x0000"
  kind: variable
  width: 4
  value: 0
- at: "0x0010"
  kind: instances
  count: 1
  stride: 8
  free: true
- at: "0x0020"
  kind: instances
  count: 4
  stride: 8
  free: true
)";

} // namespace

TEST_CASE("an effect plays its sounds on the frames its scripts say") {
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  const std::size_t slot = runner.load(madeUpScript());
  CHECK(runner.start(slot) == 0);
  CHECK(sounds.log == std::vector<Recorded>{{"play", 1}, {"held", 0x12}});
  CHECK(runner.running(slot));

  sounds.log.clear();
  runner.tick(); // frame 1
  runner.tick(); // frame 2
  CHECK(sounds.log.empty());
  runner.tick(); // frame 3: gives up, and the held sound of its sub-effect stops
  CHECK(sounds.log == std::vector<Recorded>{{"play", 15}, {"stop", RecordingSounds::HeldVoice}});
  CHECK_FALSE(runner.running(slot));
  sounds.log.clear();
  runner.tick();
  CHECK(sounds.log.empty());
}

TEST_CASE("an effect's hit check answers with the battle's hit") {
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  const std::size_t slot = runner.load(madeUpScript());
  runner.start(slot);
  runner.tick();
  sounds.log.clear();
  runner.noteHit(slot);
  runner.tick(); // frame 2: the check sees the hit
  CHECK(sounds.log == std::vector<Recorded>{{"play", 16}, {"stop", RecordingSounds::HeldVoice}});
  CHECK_FALSE(runner.running(slot));

  // A new start runs on the instance the first one freed, without the old hit.
  sounds.log.clear();
  CHECK(runner.start(slot) == 0);
  runner.tick();
  runner.tick();
  CHECK(sounds.log == std::vector<Recorded>{{"play", 1}, {"held", 0x12}});
}

TEST_CASE("a stopped effect plays nothing more and lets go of its held sound") {
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  const std::size_t slot = runner.load(madeUpScript());
  const auto section = runner.start(slot);
  REQUIRE(section.has_value());
  sounds.log.clear();
  runner.stop(slot, section.value_or(0));
  runner.tick();
  CHECK(sounds.log == std::vector<Recorded>{{"stop", RecordingSounds::HeldVoice}});
  runner.tick();
  runner.tick();
  runner.tick();
  CHECK(sounds.log.size() == 1);

  runner.start(slot);
  sounds.log.clear();
  runner.stopAll();
  CHECK(sounds.log == std::vector<Recorded>{{"stop", RecordingSounds::HeldVoice}});
}

TEST_CASE(
    "the user's disc, extracted: every extracted effect reads, and Pepper Breath sounds its breath, shot and hit") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  const std::filesystem::path effects = *content / "base" / "effect";
  REQUIRE(std::filesystem::is_directory(effects));
  std::size_t read = 0;
  for (const auto& entry : std::filesystem::directory_iterator{effects}) {
    CHECK_MESSAGE(extractedEffect(entry.path()).has_value(), entry.path().string());
    ++read;
  }
  CHECK(read > 0);

  // Pepper Breath: the breath at once, the fireball on frame 20, the hit once the battle hits.
  constexpr int ShotFrame = 20;
  constexpr int HitFrame = 24;
  constexpr int Frames = 40;
  auto pepperBreath = extractedEffect(effects / "pepper_breath");
  if (!pepperBreath) {
    FAIL_CHECK("pepper_breath does not read");
    return;
  }
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  const std::size_t slot = runner.load(std::move(*pepperBreath));
  runner.start(slot);
  CHECK(sounds.log == std::vector<Recorded>{{"play", 1}});
  sounds.log.clear();
  std::vector<std::pair<int, std::int64_t>> played;
  for (int frame = 1; frame <= Frames; ++frame) {
    if (frame == HitFrame) {
      runner.noteHit(slot);
    }
    runner.tick();
    for (const Recorded& sound : sounds.log) {
      played.emplace_back(frame, sound.value);
    }
    sounds.log.clear();
  }
  REQUIRE(played.size() >= 2);
  CHECK(played[0] == std::pair<int, std::int64_t>{ShotFrame, 14});
  CHECK(std::ranges::find(played, std::pair<int, std::int64_t>{HitFrame, 15}) != played.end());
}

TEST_CASE("a target loop sounds once on each target it hits, not every frame") {
  const auto effect = dwe::core::parseYaml(TargetLoopEffectYaml);
  const auto script = dwe::core::parseYaml(TargetLoopScriptYaml);
  REQUIRE(effect.has_value());
  REQUIRE(script.has_value());
  auto read = dwe::assets::readEffectScript(*effect, *script);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
  const TwoFighters bodies{"agum"};
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  runner.setBodies(bodies);
  const std::size_t slot = runner.load(std::move(*read));
  runner.start(slot, 0, 1);
  for (int frame = 0; frame < 4; ++frame) {
    runner.tick();
  }
  CHECK(sounds.log == std::vector<Recorded>{{"play", 7}});
}

TEST_CASE("a spawn in a routine a target loop calls does not restart the loop") {
  // battle_effect.c: BTL_spawnEFESubEffect rewinds the entity cursor, but BTL_callEFESubroutine
  // saves it and BTL_returnFromEFESubroutine restores it: one rock for the one target, not one
  // for every free instance (Tremar threw all its rocks at its target).
  const auto effect = dwe::core::parseYaml(SpawningLoopEffectYaml);
  const auto script = dwe::core::parseYaml(SpawningLoopScriptYaml);
  REQUIRE(effect.has_value());
  REQUIRE(script.has_value());
  auto read = dwe::assets::readEffectScript(*effect, *script);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
  const TwoFighters bodies{"agum"};
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  runner.setBodies(bodies);
  const std::size_t slot = runner.load(std::move(*read));
  runner.start(slot, 0, 1);
  runner.tick();
  CHECK(sounds.log == std::vector<Recorded>{{"play", 9}});
}
