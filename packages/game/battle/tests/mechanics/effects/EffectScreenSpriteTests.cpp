#include <CoreYaml.hpp>
#include <EffectRunner.hpp>
#include <EffectScript.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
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
using dwe::game::battle::effect_tests::renderingScript;
using dwe::game::battle::effect_tests::renderOf;
using dwe::game::battle::effect_tests::screenSprite;

TEST_CASE("a screen sprite is scaled and turned round its pivot, from the projection's centre or "
          "the screen's") {
  const std::string render = renderOf([](std::int32_t& at) {
    std::string out = screenSprite(at, 20, 30, 0, 100, 8192, 0);
    out += screenSprite(at, 20, 30, 90, 3000, 4096, -5);
    out += screenSprite(at, 20, 30, 0, 4096, 4096, 0);
    out += screenSprite(at, 20, 30, 0, 0x10, 4096, 0);
    return out;
  });
  NoSounds sounds;
  EffectRunner runner{sounds};
  dwe::game::battle::EffectView view;
  view.centre = {.x = 10, .y = -4};
  runner.setView(view);
  const std::vector<EffectScreenQuad> quads = firstFrame(runner, renderingScript(render, ""));
  // The third sorts past the ordering table's last entry: it is not drawn.
  REQUIRE(quads.size() == 3);
  // Twice as wide round the pivot, from the projection's centre (10, -4).
  CHECK(quads[0].corners[0] == EffectScreenPoint{.x = 14, .y = -5});
  CHECK(quads[0].corners[3] == EffectScreenPoint{.x = 46, .y = 27});
  CHECK(quads[0].u == 96);
  CHECK(quads[0].texelWidth == 16);
  CHECK(quads[0].texelHeight == 32);
  CHECK(quads[0].clutRow == 0);
  CHECK(quads[0].blend == EffectBlend::Add);
  CHECK(quads[0].order == 100);
  // A quarter turn clockwise: the top left corner (-8, -31) from the pivot goes to (31, -8); a
  // negative row is the screen's centre and palette row 5.
  CHECK(quads[1].corners[0] == EffectScreenPoint{.x = 51, .y = 22});
  CHECK(quads[1].corners[3] == EffectScreenPoint{.x = 19, .y = 38});
  CHECK(quads[1].clutRow == 5);
  CHECK(quads[1].order == 3000);
  // The last sorts at entry 0x10, nearer than the DR_OFFSET at 0x20: from the screen's centre.
  CHECK(quads[2].corners[0] == EffectScreenPoint{.x = 12, .y = -1});
  CHECK(quads[2].corners[3] == EffectScreenPoint{.x = 28, .y = 31});
}

TEST_CASE("a point projects to the screen as the original's perspective does") {
  const std::string render = renderOf([](std::int32_t& at) {
    std::string out;
    for (const std::string_view address :
         {"base+0x00a0", "base+0x00b0", "base+0x00b4", "base+0x00b8"}) {
      out += instruction(at, std::format("  op: push_address\n  address: \"{}\"", address));
    }
    out += instruction(at, "  op: sub\n  sub: project_to_screen\n  args:\n    position: 0\n"
                           "    x: 0\n    y: 0\n    depth: 0");
    return out + screenSprite(at, "base+0x00b0", "base+0x00b4", 0, "base+0x00b8", 4096, -1);
  });
  constexpr std::string_view Data = R"(- at: "0x00a0"
  kind: vector
  size: 12
  values: [100, -50, 0]
)";
  NoSounds sounds;
  EffectRunner runner{sounds};
  dwe::game::battle::EffectView view;
  view.camera.t = {.x = 0, .y = 0, .z = 1000};
  view.projection = 512;
  runner.setView(view);
  const std::vector<EffectScreenQuad> quads = firstFrame(runner, renderingScript(render, Data));
  REQUIRE(quads.size() == 1);
  // H / SZ = 512 / 1000 in 16.16 (33554): x 100 -> 51 and y -50 -> -26, the pivot (8, 31) from
  // there; the entry is SZ >> 4.
  CHECK(quads[0].corners[0] == EffectScreenPoint{.x = 43, .y = -57});
  CHECK(quads[0].order == 62);
}

TEST_CASE("a screen fade darkens the whole screen behind everything; an overlay at a near entry "
          "veils it from the screen's centre") {
  const std::string render = renderOf([](std::int32_t& at) {
    std::string out = instruction(at, "  op: push_immediate\n  value: 64");
    out += instruction(at, "  op: sub\n  sub: render_screen_fade\n  args:\n    brightness: 0");
    out += instruction(at, "  op: push_immediate\n  value: 10");
    out += instruction(at, "  op: push_address\n  address: \"base+0x00a0\"");
    out += instruction(at, "  op: push_immediate\n  value: 6");
    return out + instruction(at, "  op: sub\n  sub: render_screen_overlay\n  args:\n    depth: 0\n"
                                 "    color: 0\n    blend: 0");
  });
  constexpr std::string_view Data = R"(- at: "0x00a0"
  kind: color
  size: 12
  values: [10, 20, 30]
)";
  NoSounds sounds;
  EffectRunner runner{sounds};
  dwe::game::battle::EffectView view;
  view.screen = {.x = 427, .y = 240};
  view.centre = {.x = 5, .y = -3};
  runner.setView(view);
  const std::vector<EffectScreenQuad> quads = firstFrame(runner, renderingScript(render, Data));
  REQUIRE(quads.size() == 2);
  // The fade: the screen's corners (53 more each side of the wider screen), 64 / 128 of white
  // subtracted at entry 0xffe.
  CHECK_FALSE(quads[0].textured);
  CHECK(quads[0].corners[0] == EffectScreenPoint{.x = -213, .y = -120});
  CHECK(quads[0].corners[3] == EffectScreenPoint{.x = 213, .y = 120});
  CHECK(quads[0].color == dwe::game::battle::EffectVector{.x = 127, .y = 127, .z = 127});
  CHECK(quads[0].blend == EffectBlend::Subtract);
  CHECK(quads[0].order == 0xFFE);
  // The overlay at entry 10, nearer than the DR_OFFSET at 0x20: from the screen's centre, the whole
  // wider screen, its colour, mode 6 (semi-transparent, rate 2).
  CHECK(quads[1].corners[0] == EffectScreenPoint{.x = -213, .y = -120});
  CHECK(quads[1].corners[3] == EffectScreenPoint{.x = 213, .y = 120});
  CHECK(quads[1].color == dwe::game::battle::EffectVector{.x = 10, .y = 20, .z = 30});
  CHECK(quads[1].blend == EffectBlend::Subtract);
  CHECK(quads[1].order == 10);
}
