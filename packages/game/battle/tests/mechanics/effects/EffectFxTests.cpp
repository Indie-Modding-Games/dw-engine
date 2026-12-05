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

namespace {

// A made-up technique whose start puts a particle emitter of `kind` on its instance: strength 300
// (start offset 4800, speed 592, slowing 16), a colour and 3 frames.
EffectScript emitterScript(int kind) {
  constexpr std::string_view EmitterEffectYaml = R"(move: "made_up_charge"
header:
  sub_effect_count: 1
)";
  const std::string scriptYaml = std::string{R"(start_script:
- label: "start"
  at: "0x0100"
  op: spawn
  count: 1
  table: "base+0x0010"
  stride: 28
  ordinal: 0
- at: "0x0102"
  op: push_address
  address: "base+0x0120"
- at: "0x0104"
  op: push_address
  address: "base+0x0122"
- at: "0x0106"
  op: sub
  sub: set_sub_effect_scripts
  args:
    tick_script: "l_0120"
    render_script: "l_0122"
- at: "0x0108"
  op: sub
  sub: init_transform
- at: "0x010a"
  op: push_immediate
  value: )"} + std::to_string(kind) +
                                 R"(
- at: "0x010c"
  op: push_immediate
  value: 300
- at: "0x010e"
  op: push_address
  address: "base+0x0040"
- at: "0x0110"
  op: push_immediate
  value: 3
- at: "0x0112"
  op: sub
  sub: add_particle_emitter
  args:
    type: 0
    strength: 300
    color: "&base+0x0040"
    frames: 3
- at: "0x0114"
  op: return
- label: "l_0120"
  at: "0x0120"
  op: return
- label: "l_0122"
  at: "0x0122"
  op: return
init_script:
- label: "init"
  at: "0x0150"
  op: stop
data:
- at: "0x0010"
  kind: instances
  count: 1
  stride: 28
  free: true
- at: "0x0040"
  kind: color
  values: [300, 128, 64]
)";
  const auto effect = dwe::core::parseYaml(EmitterEffectYaml);
  const auto script = dwe::core::parseYaml(scriptYaml);
  REQUIRE(effect.has_value());
  REQUIRE(script.has_value());
  auto read = dwe::assets::readEffectScript(*effect, *script);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
  return std::move(*read);
}

std::int64_t lengthOf(const dwe::game::battle::EffectVector& v) {
  return std::llround(std::sqrt(static_cast<double>((static_cast<std::int64_t>(v.x) * v.x) +
                                                    (static_cast<std::int64_t>(v.y) * v.y) +
                                                    (static_cast<std::int64_t>(v.z) * v.z))));
}

} // namespace

TEST_CASE("a particle emitter sends one particle a frame toward its instance, drawing the "
          "battle's rand() three times for each") {
  using dwe::game::battle::EffectStreak;
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  dwe::ruleset::Random rolls = dwe::ruleset::Random::original(0x5CF299CBU);
  runner.useRolls(&rolls);
  runner.start(runner.load(emitterScript(0)), 0, 1);
  dwe::ruleset::Random expected = dwe::ruleset::Random::original(0x5CF299CBU);

  std::vector<std::vector<EffectStreak>> frames;
  for (int frame = 0; frame < 4; ++frame) {
    runner.tick();
    runner.render();
    std::vector<EffectStreak> streaks;
    for (const auto& draw : runner.draws()) {
      if (const auto* streak = std::get_if<EffectStreak>(&draw.shape)) {
        streaks.push_back(*streak);
      }
    }
    frames.push_back(std::move(streaks));
    if (frame < 3) {
      for (int roll = 0; roll < 3; ++roll) {
        static_cast<void>(expected.next());
      }
    }
    CHECK(rolls.state() == expected.state());
  }
  // One particle more each frame; on its third frame the emitter ends and draws nothing.
  REQUIRE(frames.size() == 4);
  CHECK(frames[0].size() == 1);
  CHECK(frames[1].size() == 2);
  CHECK(frames[2].empty());
  CHECK(frames[3].empty());
  const EffectStreak& first = frames[0][0];
  // Colour bytes: 300 keeps 44.
  CHECK(first.color == dwe::game::battle::EffectVector{44, 128, 64});
  CHECK(first.glows);
  // After a frame it is 4208 of 4800 away: 14 sixteenths of the start offset's 300 units.
  CHECK(lengthOf(first.from) >= 260);
  CHECK(lengthOf(first.from) <= 264);
  // The next frame it is 4208 - 576 = 3632 away: 12 sixteenths.
  CHECK(lengthOf(frames[1][0].from) >= 223);
  CHECK(lengthOf(frames[1][0].from) <= 227);
}

TEST_CASE("a particle emitter of a line kind draws streaks, and its instance's end stops it") {
  using dwe::game::battle::EffectStreak;
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  const std::size_t slot = runner.load(emitterScript(1));
  const std::optional<std::size_t> section = runner.start(slot, 0, 1);
  REQUIRE(section.has_value());
  runner.tick();
  runner.render();
  REQUIRE(runner.draws().size() == 1);
  const auto* streak = std::get_if<EffectStreak>(&runner.draws()[0].shape);
  REQUIRE(streak != nullptr);
  CHECK_FALSE(streak->glows);
  // Kind 1: from 16 / 16 to 4 / 16 of the particle's distance.
  CHECK(lengthOf(streak->from) > lengthOf(streak->to) * 3);
  runner.stop(slot, *section);
  runner.tick();
  runner.render();
  CHECK(runner.draws().empty());
}

namespace {

// A made-up technique whose start puts a cloud at a point.
EffectScript cloudScript() {
  constexpr std::string_view CloudEffectYaml = R"(move: "made_up_stomp"
header:
  sub_effect_count: 1
)";
  constexpr std::string_view CloudScriptYaml = R"(start_script:
- label: "start"
  at: "0x0100"
  op: push_address
  address: "base+0x0040"
- at: "0x0102"
  op: sub
  sub: add_cloud
  args:
    position: "&base+0x0040"
- at: "0x0104"
  op: return
init_script:
- label: "init"
  at: "0x0150"
  op: stop
data:
- at: "0x0040"
  kind: vector
  values: [120, -300, 900]
)";
  const auto effect = dwe::core::parseYaml(CloudEffectYaml);
  const auto script = dwe::core::parseYaml(CloudScriptYaml);
  REQUIRE(effect.has_value());
  REQUIRE(script.has_value());
  auto read = dwe::assets::readEffectScript(*effect, *script);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
  return std::move(*read);
}

} // namespace

TEST_CASE("a cloud rises from the ground under its point for 14 frames, growing and fading") {
  using dwe::game::battle::EffectCloud;
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  runner.start(runner.load(cloudScript()), 0, 1);
  std::vector<EffectCloud> clouds;
  for (int frame = 0; frame < 16; ++frame) {
    runner.tick();
    runner.render();
    for (const auto& draw : runner.draws()) {
      if (const auto* cloud = std::get_if<EffectCloud>(&draw.shape)) {
        clouds.push_back(*cloud);
      }
    }
  }
  // Added by the start, a frame older on each tick, gone on its 14th: frames 1 to 13 are drawn.
  REQUIRE(clouds.size() == 13);
  CHECK(clouds.front() ==
        EffectCloud{
            .position = {.x = 120, .y = -54, .z = 900}, .u = 0, .shade = 0x80, .scale = 0x2ee0});
  CHECK(clouds.back() ==
        EffectCloud{
            .position = {.x = 120, .y = -99, .z = 900}, .u = 0x60, .shade = 0x40, .scale = 0x6400});
}

namespace {

// A made-up technique whose start puts a 4-frame flash of mode `mode` at a point: size 0 to 4096,
// colour (200, 100, 0) to (200, 100, 0).
EffectScript flashScript(int mode) {
  constexpr std::string_view FlashEffectYaml = R"(move: "made_up_glare"
header:
  sub_effect_count: 1
)";
  const std::string scriptYaml = std::string{R"(start_script:
- label: "start"
  at: "0x0100"
  op: push_immediate
  value: )"} + std::to_string(mode) +
                                 R"(
- at: "0x0102"
  op: push_address
  address: "base+0x0040"
- at: "0x0104"
  op: push_immediate
  value: 33
- at: "0x0106"
  op: push_immediate
  value: 4
- at: "0x0108"
  op: push_immediate
  value: 0
- at: "0x010a"
  op: push_immediate
  value: 4096
- at: "0x010c"
  op: push_address
  address: "base+0x0050"
- at: "0x010e"
  op: push_address
  address: "base+0x0050"
- at: "0x0110"
  op: sub
  sub: create_flash
  args:
    mode: )" + std::to_string(mode) +
                                 R"(
    position: "&base+0x0040"
    fixed_depth: 33
    duration: 4
    scale_start: 0
    scale_end: 4096
    color_start: "&base+0x0050"
    color_end: "&base+0x0050"
- at: "0x0112"
  op: return
init_script:
- label: "init"
  at: "0x0150"
  op: stop
data:
- at: "0x0040"
  kind: vector
  values: [120, -300, 900]
- at: "0x0050"
  kind: color
  values: [200, 100, 0]
)";
  const auto effect = dwe::core::parseYaml(FlashEffectYaml);
  const auto script = dwe::core::parseYaml(scriptYaml);
  REQUIRE(effect.has_value());
  REQUIRE(script.has_value());
  auto read = dwe::assets::readEffectScript(*effect, *script);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
  return std::move(*read);
}

std::vector<dwe::game::battle::EffectFlash> flashFrames(int mode, int frames) {
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  runner.start(runner.load(flashScript(mode)), 0, 1);
  std::vector<dwe::game::battle::EffectFlash> flashes;
  for (int frame = 0; frame < frames; ++frame) {
    runner.tick();
    runner.render();
    for (const auto& draw : runner.draws()) {
      if (const auto* flash = std::get_if<dwe::game::battle::EffectFlash>(&draw.shape)) {
        flashes.push_back(*flash);
      }
    }
  }
  return flashes;
}

} // namespace

TEST_CASE("a flash grows and fades over its frames on the light sheet's quarter of its mode") {
  using dwe::game::battle::EffectBlend;
  const std::vector<dwe::game::battle::EffectFlash> flashes = flashFrames(0, 6);
  // Made by the start and a frame older on each tick, it ends on its 4th: frames 1 to 3 draw.
  REQUIRE(flashes.size() == 3);
  CHECK(flashes[0].position == dwe::game::battle::EffectVector{120, -300, 900});
  CHECK(flashes[0].size == 1024);
  CHECK(flashes[2].size == 3072);
  CHECK(flashes[0].u == 0x40);
  CHECK(flashes[0].blend == EffectBlend::Add);
  CHECK(flashes[0].fixedDepth == 33);
  // The fade: _sin(lerp(0x80, 0x14)) = _sin(101) is about 0.95 on frame 1, about 0.62 on frame 3.
  CHECK(flashes[0].color.x >= 187);
  CHECK(flashes[0].color.x <= 190);
  CHECK(flashes[0].color.z == 0);
  CHECK(flashes[2].color.x < flashes[1].color.x);
  CHECK(flashes[1].color.x < flashes[0].color.x);
  // The swell: grows over the first 0x17 frames.
  CHECK(flashes[0].bump > 1);
  CHECK(flashes[1].bump > flashes[0].bump);
}

TEST_CASE("a flash of mode 1 takes the sheet's other quarter, and one of mode 0x20 subtracts") {
  CHECK(flashFrames(1, 2).at(0).u == 0);
  const std::vector<dwe::game::battle::EffectFlash> dark = flashFrames(0x20, 2);
  REQUIRE(dark.size() == 2);
  CHECK(dark[0].u == 0x40);
  CHECK(dark[0].blend == dwe::game::battle::EffectBlend::Subtract);
  // An unknown mode makes nothing.
  CHECK(flashFrames(2, 2).empty());
}
