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

#include "EffectScreenSupport.hpp"
#include "EffectTestSupport.hpp"

using dwe::assets::EffectScript;
using dwe::game::battle::EffectBodies;
using dwe::game::battle::EffectDraw;
using dwe::game::battle::EffectModel;
using dwe::game::battle::EffectRunner;
using dwe::game::battle::EffectSprite;
using dwe::game::battle::effect_tests::extractedEffect;
using dwe::game::battle::effect_tests::pushes;
using dwe::game::battle::effect_tests::readScript;
using dwe::game::battle::effect_tests::RecordingSounds;
using dwe::game::battle::effect_tests::SpawnOneYaml;
using dwe::game::battle::effect_tests::TwoFighters;

namespace {

// A made-up effect that draws: its instance starts on the source's bone of the bone list's entry
// for its species, 100 units over the node, and each frame draws a centred sprite there (scale 64,
// texels 0 to 31, colour 50, 50, 80) and its model's object 1 (scale 1, 0.5, 1), which the init
// script coloured 50, 50, 80.
constexpr std::string_view DrawingEffectYaml = R"(move: "made_up_spark"
header:
  sub_effect_count: 1
uv_anim_count: 2
)";

// Its start script after the spawn, and its render script up to the sprite's sizes and texels.
constexpr std::string_view DrawingStart = R"(- at: "0x0102"
  op: push_address
  address: "base+0x0060"
- at: "0x0104"
  op: sub
  sub: check_tech_compatibility
  args:
    bone_offsets: "&base+0x0060"
- at: "0x0106"
  op: push_address
  address: "base+0x0120"
- at: "0x0108"
  op: push_address
  address: "base+0x0130"
- at: "0x010a"
  op: sub
  sub: set_sub_effect_scripts
  args:
    tick_script: "l_0120"
    render_script: "l_0130"
- at: "0x010c"
  op: sub
  sub: init_transform
- at: "0x010e"
  op: return
- label: "l_0120"
  at: "0x0120"
  op: return
- label: "l_0130"
  at: "0x0130"
  op: push_address
  address: "instance+0x0004"
- at: "0x0132"
  op: push_address
  address: "base+0x0040"
)";
// The sprite's render, the model's draw and the init script that colours it.
constexpr std::string_view DrawingEnd = R"(- at: "0x0140"
  op: sub
  sub: render_centered_sprite
  args:
    position: "&instance+0x0004"
    color: "&base+0x0040"
    scale_x: 64
    scale_y: 64
    u_offset: 0
    v_offset: 0
    width: 31
    height: 31
- at: "0x0142"
  op: push_immediate
  value: 1
- at: "0x0144"
  op: push_address
  address: "base+0x0050"
- at: "0x0146"
  op: sub
  sub: draw_tmd
  args:
    object_index: 1
    scale: "&base+0x0050"
- at: "0x0148"
  op: return
init_script:
- label: "init"
  at: "0x0150"
  op: push_immediate
  value: 1
- at: "0x0152"
  op: push_address
  address: "base+0x0040"
- at: "0x0154"
  op: sub
  sub: set_model_object_color
  args:
    object_index: 1
    color: "&base+0x0040"
- at: "0x0156"
  op: stop
data:
- at: "0x0010"
  kind: instances
  count: 1
  stride: 28
  free: true
- at: "0x0040"
  kind: color
  values: [50, 50, 80]
- at: "0x0050"
  kind: vector
  values: [4096, 2048, 4096]
- at: "0x0060"
  kind: bone_offsets
  entries:
  - digimon: "palm"
    bone: 0
    offset: [0, 0, 0]
  - digimon: "agum"
    bone: 0
    offset: [0, -100, 0]
)";

EffectScript drawingScript() {
  std::int32_t sizes = 0x0134;
  const std::string script = std::string{SpawnOneYaml} + std::string{DrawingStart} +
                             pushes(sizes, {"64", "64", "0", "0", "31", "31"}) +
                             std::string{DrawingEnd};
  return readScript(DrawingEffectYaml, script);
}

// Runs an effect from fighter 0 at fighter 1 for some frames, keeping what each frame drew.
std::vector<std::vector<EffectDraw>> drawsOf(EffectScript script, const EffectBodies& bodies,
                                             int frames) {
  RecordingSounds sounds;
  EffectRunner runner{sounds};
  runner.setBodies(bodies);
  const std::size_t slot = runner.load(std::move(script));
  runner.start(slot, 0, 1);
  std::vector<std::vector<EffectDraw>> out;
  for (int frame = 0; frame < frames; ++frame) {
    runner.tick();
    runner.render();
    out.push_back(runner.draws());
  }
  return out;
}

} // namespace

TEST_CASE(
    "the user's disc, extracted: Spit Fire's trail of sprites flies from the attacker toward its target") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  auto script = extractedEffect(*content / "base" / "effect" / "spit_fire");
  REQUIRE(script.has_value());
  const TwoFighters bodies{"agum"};
  constexpr int Frames = 30;
  const auto frames = drawsOf(std::move(*script), bodies, Frames);
  std::vector<std::int32_t> fronts;
  for (const std::vector<EffectDraw>& drawn : frames) {
    std::optional<std::int32_t> front;
    for (const EffectDraw& draw : drawn) {
      const auto* sprite = std::get_if<EffectSprite>(&draw.shape);
      REQUIRE(sprite != nullptr);
      CHECK(sprite->blend == dwe::game::battle::EffectBlend::Add);
      CHECK(sprite->width == 32);
      front = std::max(front.value_or(sprite->position.x), sprite->position.x);
    }
    if (front) {
      fronts.push_back(*front);
    }
  }
  REQUIRE(fronts.size() > 4);
  // It moves 35 units a frame along the attacker's facing.
  CHECK(fronts.back() > fronts.front());
  CHECK(fronts.back() <= TwoFighters::Distance + TwoFighters::Distance / 2);
}

TEST_CASE(
    "the user's disc, extracted: Sonic Jab and Poison Claw draw their model's object at the attacker") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  for (const auto& [move, species] : {std::pair{"sonic_jab", "agum"}, {"poison_claw", "palm"}}) {
    CAPTURE(move);
    auto script = extractedEffect(*content / "base" / "effect" / move);
    REQUIRE(script.has_value());
    const TwoFighters bodies{species};
    constexpr int Frames = 20;
    std::size_t models = 0;
    for (const std::vector<EffectDraw>& drawn : drawsOf(std::move(*script), bodies, Frames)) {
      for (const EffectDraw& draw : drawn) {
        if (const auto* model = std::get_if<EffectModel>(&draw.shape)) {
          CHECK(model->object == 1);
          CHECK(model->color == dwe::game::battle::EffectVector{60, 60, 60});
          ++models;
        }
      }
    }
    CHECK(models > 0);
  }
}

TEST_CASE(
    "the user's disc, extracted: Meteor Wing lands its hit by the defender, on the side its check touched") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  const auto source = [&](std::string_view move) {
    return extractedEffect(*content / "base" / "effect" / std::string{move});
  };
  const TwoFighters bodies{"bird"};
  const dwe::game::battle::ScriptedFlights flights{source, bodies};
  const std::optional<dwe::game::battle::EffectLanding> landing =
      flights.landing("meteor_wing", 0, 1, std::nullopt);
  REQUIRE(landing.has_value());
  REQUIRE(landing->at.has_value());
  // BTL_checkTargetCollision leaves the point its radius from the defender's root, which the
  // effect adds to the defender's bone: (950, -8) here, never what the instance held before.
  CHECK(std::abs(landing->at->x - TwoFighters::Distance) <= TwoFighters::Radius);
  CHECK(std::abs(landing->at->z) <= TwoFighters::Radius);
}

TEST_CASE("an effect's bone list decodes by species") {
  const EffectScript script = drawingScript();
  CHECK(script.modelObjects == 2);
  const auto found = script.boneOffsets.find(0x60);
  REQUIRE(found != script.boneOffsets.end());
  REQUIRE(found->second.size() == 2);
  CHECK(found->second[1] ==
        dwe::assets::EffectBoneOffset{.species = "agum", .bone = 0, .offset = {0, -100, 0}});
}

TEST_CASE("a render script's sprite and model come out as draws on the source's bone") {
  const TwoFighters bodies{"agum"};
  const auto frames = drawsOf(drawingScript(), bodies, 2);
  REQUIRE(frames.size() == 2);
  REQUIRE(frames[1].size() == 2);
  // The node is 150 units up (y -150); the entry's offset lifts it 100 more.
  const dwe::game::battle::EffectVector at{0, -TwoFighters::Height / 2 - 100, 0};
  const auto* sprite = std::get_if<EffectSprite>(&frames[1][0].shape);
  REQUIRE(sprite != nullptr);
  CHECK(sprite->position == at);
  CHECK(sprite->color == dwe::game::battle::EffectVector{50, 50, 80});
  CHECK(sprite->scaleX == 64);
  CHECK(sprite->width == 32);
  CHECK(sprite->height == 32);
  CHECK(sprite->pivotX == 15);
  CHECK(sprite->blend == dwe::game::battle::EffectBlend::Add);
  const auto* model = std::get_if<EffectModel>(&frames[1][1].shape);
  REQUIRE(model != nullptr);
  CHECK(model->object == 1);
  CHECK(model->color == dwe::game::battle::EffectVector{50, 50, 80});
  CHECK(model->transform.t == at);
  // The source faces +x (rotation.vy 3072): RotMatrix's columns scaled by 1, 0.5, 1.
  CHECK(model->transform.m[0] == std::array<std::int32_t, 3>{0, 0, -4096});
  CHECK(model->transform.m[1] == std::array<std::int32_t, 3>{0, 2048, 0});
  CHECK(model->transform.m[2] == std::array<std::int32_t, 3>{4096, 0, 0});
}

TEST_CASE("an effect whose bone list lacks the source's species draws nothing") {
  const TwoFighters bodies{"gabu"};
  const auto frames = drawsOf(drawingScript(), bodies, 2);
  CHECK(std::ranges::all_of(frames, [](const auto& drawn) { return drawn.empty(); }));
}

TEST_CASE("an effect whose bone list lacks an added species draws on it") {
  const dwe::assets::SpeciesEffects none;
  const TwoFighters bodies{"pack:newcomer", &none};
  const auto frames = drawsOf(drawingScript(), bodies, 2);
  CHECK(std::ranges::none_of(frames, [](const auto& drawn) { return drawn.empty(); }));
}

TEST_CASE("the user's disc, extracted: every extracted effect runs and draws on two fighters") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  constexpr int Frames = 60;
  constexpr int HitFrame = 30;
  std::size_t drawing = 0;
  std::size_t effects = 0;
  for (const auto& entry : std::filesystem::directory_iterator{*content / "base" / "effect"}) {
    auto script = extractedEffect(entry.path());
    if (!script) {
      continue;
    }
    // The species of the bone list's first entry, so the technique is the source's.
    std::string species = "agum";
    if (!script->boneOffsets.empty() && !script->boneOffsets.begin()->second.empty()) {
      species = script->boneOffsets.begin()->second.front().species;
    }
    const TwoFighters bodies{species};
    RecordingSounds sounds;
    EffectRunner runner{sounds};
    runner.setBodies(bodies);
    const std::size_t slot = runner.load(std::move(*script));
    runner.start(slot, 0, 1);
    bool drew = false;
    for (int frame = 0; frame < Frames; ++frame) {
      if (frame == HitFrame) {
        runner.noteHit(slot);
      }
      runner.tick();
      runner.render();
      drew = drew || !runner.draws().empty();
    }
    drawing += drew ? 1 : 0;
    ++effects;
  }
  MESSAGE(drawing << " of " << effects << " effects draw");
  CHECK(drawing > effects / 2);
}
