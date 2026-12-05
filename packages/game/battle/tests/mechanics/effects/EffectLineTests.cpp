#include <CoreYaml.hpp>
#include <EffectRunner.hpp>
#include <EffectScript.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "EffectScreenSupport.hpp"
#include "EffectTestSupport.hpp"

using dwe::assets::EffectScript;
using dwe::game::battle::EffectBlend;
using dwe::game::battle::EffectRunner;
using dwe::game::battle::EffectScreenPoint;
using dwe::game::battle::EffectScreenQuad;
using dwe::game::battle::effect_tests::firstFrame;
using dwe::game::battle::effect_tests::instruction;
using dwe::game::battle::effect_tests::NoSounds;
using dwe::game::battle::effect_tests::pushes;
using dwe::game::battle::effect_tests::renderingScript;
using dwe::game::battle::effect_tests::renderOf;
using dwe::game::battle::effect_tests::screenLines;
using dwe::game::battle::effect_tests::screenSprite;
using dwe::game::battle::effect_tests::subOf;

TEST_CASE("both viewport distance sub-ops give the projection distance now in use") {
  // battle_effect.c: BTL_getViewportDistance and BTL_getViewportDistance2 (Confused Storm reads the
  // first one to put its spiral in front of the camera); each sprite sorts at what it was given.
  const std::string render = renderOf([](std::int32_t& at) {
    std::string out = pushes(at, {"base+0x00d0"});
    out += subOf(at, "get_viewport_distance", 1);
    out += pushes(at, {"base+0x00d4"});
    out += subOf(at, "get_viewport_distance_2", 1);
    out += screenSprite(at, 0, 0, 0, "base+0x00d0", 4096, -1);
    return out + screenSprite(at, 0, 0, 0, "base+0x00d4", 4096, -1);
  });
  constexpr std::string_view Data = R"(- at: "0x00d0"
  kind: int32
  size: 4
  value: 0
- at: "0x00d4"
  kind: int32
  size: 4
  value: 0
)";
  NoSounds sounds;
  EffectRunner runner{sounds};
  dwe::game::battle::EffectView view;
  view.projection = 700;
  runner.setView(view);
  const std::vector<EffectScreenQuad> quads = firstFrame(runner, renderingScript(render, Data));
  REQUIRE(quads.size() == 2);
  CHECK(quads[0].order == 700);
  CHECK(quads[1].order == 700);
}

TEST_CASE("a line is drawn from the projection's centre, four times round at half the colour "
          "with flag 0x20") {
  const std::string render = renderOf([](std::int32_t& at) {
    std::string out = pushes(at, {"10", "20", "30", "40", "base+0x00a0", "100", "0"});
    out += subOf(at, "render_line", 7);
    out += pushes(at, {"10", "20", "30", "40", "base+0x00a0", "100", "32"});
    out += subOf(at, "render_line", 7);
    out += pushes(at, {"10", "20", "30", "40", "base+0x00a0", "32", "0"});
    out += subOf(at, "render_line", 7);
    return out;
  });
  constexpr std::string_view Data = R"(- at: "0x00a0"
  kind: color
  size: 12
  values: [200, 101, 7]
)";
  NoSounds sounds;
  EffectRunner runner{sounds};
  dwe::game::battle::EffectView view;
  view.centre = {.x = 5, .y = -3};
  runner.setView(view);
  firstFrame(runner, renderingScript(render, Data));
  const auto lines = screenLines(runner);
  // The last sorts at entry 0x20, which is not drawn.
  REQUIRE(lines.size() == 5);
  CHECK(lines[0].from == EffectScreenPoint{.x = 15, .y = 17});
  CHECK(lines[0].to == EffectScreenPoint{.x = 35, .y = 37});
  CHECK(lines[0].color == dwe::game::battle::EffectVector{.x = 200, .y = 101, .z = 7});
  CHECK(lines[0].blend == EffectBlend::Opaque);
  CHECK(lines[0].order == 100);
  CHECK(lines[1].from == EffectScreenPoint{.x = 16, .y = 17});
  CHECK(lines[2].from == EffectScreenPoint{.x = 15, .y = 18});
  CHECK(lines[1].color == dwe::game::battle::EffectVector{.x = 100, .y = 50, .z = 3});
  CHECK(lines[1].blend == EffectBlend::Add);
}

TEST_CASE("wireframes project through the fixed effect camera from the screen's centre until it "
          "is restored") {
  const std::string render = renderOf([](std::int32_t& at) {
    std::string out = subOf(at, "setup_fixed_camera", 0);
    out += pushes(at, {"base+0x00d0"});
    out += subOf(at, "get_viewport_distance_2", 1);
    // A 1000 x 1000 square at y 0 through the origin, two lines each way.
    out += pushes(at, {"base+0x00a0", "base+0x00b0", "base+0x00c0", "-500", "500", "1", "-500",
                       "500", "1", "0"});
    out += subOf(at, "render_wireframe_grid", 10);
    out += subOf(at, "restore_camera", 0);
    out += pushes(at, {"base+0x00a0", "base+0x00a0", "base+0x00c0"});
    out += subOf(at, "render_wireframe_box", 3);
    return out;
  });
  constexpr std::string_view Data = R"(- at: "0x00a0"
  kind: vector
  size: 12
  values: [0, 0, 0]
- at: "0x00b0"
  kind: vector
  size: 12
  values: [0, 0, 0]
- at: "0x00c0"
  kind: color
  size: 12
  values: [1, 2, 3]
- at: "0x00d0"
  kind: int32
  size: 4
  value: 0
)";
  NoSounds sounds;
  EffectRunner runner{sounds};
  dwe::game::battle::EffectView view;
  view.centre = {.x = 40, .y = 40};
  view.projection = 900;
  view.camera.t = {.x = 0, .y = 0, .z = 1000};
  runner.setView(view);
  firstFrame(runner, renderingScript(render, Data));
  const auto lines = screenLines(runner);
  // Two lines each way, then the box's 12 edges through the battle's camera: a zero box at the
  // origin is the screen's centre.
  REQUIRE(lines.size() == 4 + 12);
  // The fixed camera (H 512, 2000 away): (-500, 0, -500) at depth 1500 is at x -171 and
  // (-500, 0, 500) at depth 2500 at x -103, whatever the projection's centre.
  CHECK(lines[0].from == EffectScreenPoint{.x = -171, .y = 0});
  CHECK(lines[0].to == EffectScreenPoint{.x = -103, .y = 0});
  CHECK(lines[0].order == 0xFFD);
  CHECK(lines[4].from == EffectScreenPoint{.x = 0, .y = 0});
  CHECK(lines[4].order == 0x22);
  CHECK(lines[4].color == dwe::game::battle::EffectVector{.x = 1, .y = 2, .z = 3});
}

TEST_CASE("palette loads rewrite a row of the effect's palette from a colour on, and keep it") {
  const std::string render = renderOf([](std::int32_t& at) {
    std::string out = pushes(at, {"10000", "2", "base+0x00a0", "3"});
    out += subOf(at, "queue_clut_load", 4);
    out += pushes(at, {"3", "14", "3", "base+0x00e0"});
    out += subOf(at, "load_clut_colors", 4);
    out += pushes(at, {"4", "0", "17", "base+0x00e0"});
    out += subOf(at, "load_clut_colors", 4);
    return out;
  });
  constexpr std::string_view Data = R"(- at: "0x00a0"
  kind: clut_row
  size: 40
  colors: ["0x0001", "0x0002", "0x0003", "0x0004", "0x0005", "0x0006", "0x0007", "0x0008",
           "0x0009", "0x000a", "0x000b", "0x000c", "0x000d", "0x000e", "0x000f", "0x0010",
           "0x0011", "0x0012", "0x0013", "0x8014"]
- at: "0x00e0"
  kind: clut_colors
  size: 24
  colors:
  - [31, 0, 0, 1]
  - [0, 31, 0, 0]
  - [1, 2, 3, 0]
)";
  NoSounds sounds;
  EffectRunner runner{sounds};
  const std::size_t slot = runner.load(renderingScript(render, Data));
  REQUIRE(runner.start(slot, 0, 1).has_value());
  runner.tick();
  runner.render();
  const dwe::game::battle::EffectPalettes& palettes = runner.palettes(slot);
  // Row 2: the 16 colours from the fourth on.
  REQUIRE(palettes.contains(2));
  CHECK(palettes.at(2).colors[0] == 0x0004);
  CHECK(palettes.at(2).colors[15] == 0x0013);
  // Row 3: three colours from the 15th, red with STP and green; the third falls past the row.
  REQUIRE(palettes.contains(3));
  CHECK_FALSE(palettes.at(3).colors[13].has_value());
  CHECK(palettes.at(3).colors[14] == 0x801F);
  CHECK(palettes.at(3).colors[15] == 0x03E0);
  // A count past 16 loads nothing.
  CHECK_FALSE(palettes.contains(4));
  // The rows stay as the scripts left them.
  runner.tick();
  CHECK(runner.palettes(slot).size() == 2);
}

TEST_CASE("a particle flash draws its texels four times round its point, mirrored, in two rows") {
  const std::string render = renderOf([](std::int32_t& at) {
    std::string out = pushes(at, {"10", "20", "128", "0", "32", "32", "1024", "100", "1"});
    out += subOf(at, "render_particle_flash", 9);
    out += pushes(at, {"10", "20", "128", "0", "32", "32", "1024", "32", "1"});
    out += subOf(at, "render_particle_flash", 9);
    out += pushes(at, {"400", "20", "128", "0", "32", "32", "1024", "100", "1"});
    out += subOf(at, "render_particle_flash", 9);
    return out;
  });
  NoSounds sounds;
  EffectRunner runner{sounds};
  dwe::game::battle::EffectView view;
  view.centre = {.x = 5, .y = -5};
  runner.setView(view);
  const std::vector<EffectScreenQuad> quads = firstFrame(runner, renderingScript(render, ""));
  // Only the first: the second sorts in front of entry 0x21 and the third is off the screen.
  REQUIRE(quads.size() == 8);
  // 32 pixels a side; the top left copy's upper row, 16 high, its texels' upper half.
  CHECK(quads[0].corners[0] == EffectScreenPoint{.x = -17, .y = -17});
  CHECK(quads[0].corners[3] == EffectScreenPoint{.x = 15, .y = -1});
  CHECK(quads[0].u == 128);
  CHECK(quads[0].texelWidth == 31);
  CHECK(quads[0].texelHeight == 15);
  CHECK(quads[0].blend == EffectBlend::Add);
  CHECK(quads[0].clutRow == 1);
  CHECK(quads[0].order == 100);
  // Its lower row ends on the point.
  CHECK(quads[1].corners[0] == EffectScreenPoint{.x = -17, .y = -1});
  CHECK(quads[1].corners[3] == EffectScreenPoint{.x = 15, .y = 15});
  CHECK(quads[1].v == 16);
  // The copy to the right starts at its far edge: its texels run the other way.
  CHECK(quads[2].corners[0] == EffectScreenPoint{.x = 47, .y = -17});
  CHECK(quads[2].corners[1] == EffectScreenPoint{.x = 15, .y = -17});
  // The copy below starts at its bottom edge.
  CHECK(quads[4].corners[0] == EffectScreenPoint{.x = -17, .y = 47});
  CHECK(quads[6].corners[0] == EffectScreenPoint{.x = 47, .y = 47});
}
