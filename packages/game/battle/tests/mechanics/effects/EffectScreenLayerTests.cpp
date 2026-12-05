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
using dwe::game::battle::effect_tests::NoSounds;
using dwe::game::battle::effect_tests::renderingScript;

namespace {

// Winter Blast's tile offsets and tiles (base+0x0122 and base+0x012a), at 0x40 and 0x48.
constexpr std::string_view TilesData = R"(- at: "0x0040"
  kind: tile_offsets
  size: 8
  values: [0, 0, 128, 160]
- at: "0x0048"
  kind: tile_map
  size: 99
  tiles:
  - [3, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3]
  - [1, 1, 2, 3, 1, 2, 3, 1, 2, 3, 1]
  - [3, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3]
  - [2, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2]
  - [3, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3]
  - [1, 1, 2, 3, 1, 2, 3, 1, 2, 3, 1]
  - [3, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3]
  - [3, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2]
  - [3, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3]
)";

// render_scrolling_background with scroll (37, -5) and brightness 60.
constexpr std::string_view ScrollingRender = R"(  at: "0x0122"
  op: push_address
  address: "base+0x0048"
- at: "0x0124"
  op: push_address
  address: "base+0x0040"
- at: "0x0126"
  op: push_immediate
  value: 37
- at: "0x0128"
  op: push_immediate
  value: -5
- at: "0x012a"
  op: push_immediate
  value: 60
- at: "0x012c"
  op: sub
  sub: render_scrolling_background
  args:
    tile_map: "&base+0x0048"
    tile_offsets: "&base+0x0040"
    scroll_x: 37
    scroll_y: -5
    brightness: 60
- at: "0x012e"
  op: return)";

} // namespace

TEST_CASE("a scrolling background lays its 11 by 9 tiles over the screen, wrapped by its scroll") {
  NoSounds sounds;
  EffectRunner runner{sounds};
  const std::vector<EffectScreenQuad> quads =
      firstFrame(runner, renderingScript(ScrollingRender, TilesData));
  REQUIRE(quads.size() == 99);
  // Scroll x 37: the second column of tiles first, 5 pixels right of 0xc0 left of the centre.
  // Scroll y -5 wraps to 251: the eighth row first, 27 pixels below 0x98 up.
  const EffectScreenQuad& first = quads.front();
  CHECK(first.corners[0] == EffectScreenPoint{.x = -187, .y = -125});
  CHECK(first.corners[3] == EffectScreenPoint{.x = -155, .y = -93});
  // Row 7, column 1: tile 2, whose offset is 128; added in grey 60, 31 texels a side.
  CHECK(first.u == 128);
  CHECK(first.v == 0);
  CHECK(first.texelWidth == 31);
  CHECK(first.color == dwe::game::battle::EffectVector{.x = 60, .y = 60, .z = 60});
  CHECK(first.blend == EffectBlend::Add);
  CHECK(first.order == 0x1E);
  CHECK(quads[1].u == 160); // row 7, column 2: tile 3
  // The last: row 6, column 0 (tile 3, offset 160), 10 and 8 tiles on.
  const EffectScreenQuad& last = quads.back();
  CHECK(last.corners[0] == EffectScreenPoint{.x = 133, .y = 131});
  CHECK(last.u == 160);
}

TEST_CASE("a scrolling background repeats its tiles out to a wider screen's edges") {
  NoSounds sounds;
  EffectRunner runner{sounds};
  dwe::game::battle::EffectView view;
  view.screen = {.x = 427, .y = 240};
  runner.setView(view);
  const std::vector<EffectScreenQuad> quads =
      firstFrame(runner, renderingScript(ScrollingRender, TilesData));
  // Two more columns each side, the same rows.
  REQUIRE(quads.size() == 15 * 9);
  CHECK(quads.front().corners[0] == EffectScreenPoint{.x = -251, .y = -125});
  // The grid wraps: columns 10 and 0 of row 7 (tiles 2 and 3) come before column 1.
  CHECK(quads[0].u == 128);
  CHECK(quads[1].u == 160);
  CHECK(quads[2].corners[0] == EffectScreenPoint{.x = -187, .y = -125});
}

TEST_CASE("a scrolling background covers the whole screen wherever the projection's centre is") {
  NoSounds sounds;
  EffectRunner runner{sounds};
  dwe::game::battle::EffectView view;
  // The forest battle's drawing offset (125, 384): the projection's centre 264 below the screen's.
  view.centre = {.x = -35, .y = 264};
  runner.setView(view);
  const std::vector<EffectScreenQuad> quads =
      firstFrame(runner, renderingScript(ScrollingRender, TilesData));
  // At entry 0x1e, nearer than the DR_OFFSET at 0x20 that puts the origin back on the screen's
  // centre: the original's 11 x 9 tiles round the screen's centre, as without a drawing offset.
  REQUIRE(quads.size() == 11 * 9);
  CHECK(quads.front().corners[0] == EffectScreenPoint{.x = -187, .y = -125});
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t right = 0;
  std::int32_t bottom = 0;
  for (const EffectScreenQuad& quad : quads) {
    left = std::min(left, quad.corners[0].x);
    top = std::min(top, quad.corners[0].y);
    right = std::max(right, quad.corners[3].x);
    bottom = std::max(bottom, quad.corners[3].y);
  }
  CHECK(left <= -160);
  CHECK(top <= -120);
  CHECK(right >= 160);
  CHECK(bottom >= 120);
}

TEST_CASE("parallax sprites move by their depth times the offset and wrap as the original's do") {
  constexpr std::string_view Render = R"(  at: "0x0122"
  op: push_address
  address: "base+0x00a0"
- at: "0x0124"
  op: push_immediate
  value: 10
- at: "0x0126"
  op: push_immediate
  value: -300
- at: "0x0128"
  op: sub
  sub: render_parallax_sprites
  args:
    sprites: "&base+0x00a0"
    offset_x: 10
    offset_y: -300
- at: "0x012a"
  op: return)";
  constexpr std::string_view Data = R"(- at: "0x00a0"
  kind: parallax_sprites
  size: 22
  entries:
  - {size: 32, x: 200, y: 200, depth: 243, u: 32}
  - {size: 32, x: 250, y: 0, depth: 115, u: 96}
)";
  NoSounds sounds;
  EffectRunner runner{sounds};
  // Placed from the screen's centre (entry 0x1e) whatever the drawing offset.
  dwe::game::battle::EffectView view;
  view.centre = {.x = -35, .y = 264};
  runner.setView(view);
  const std::vector<EffectScreenQuad> quads = firstFrame(runner, renderingScript(Render, Data));
  REQUIRE(quads.size() == 2);
  // 243 * 210 >> 7 = 398, 0xc8 left: 198; 243 * -100 >> 7 = -190, + 280, 0xa0 up: -70; side
  // 32 * 243 >> 8 = 30.
  CHECK(quads[0].corners[0] == EffectScreenPoint{.x = 198, .y = -70});
  CHECK(quads[0].corners[3] == EffectScreenPoint{.x = 228, .y = -40});
  CHECK(quads[0].u == 32);
  CHECK(quads[0].clutRow == 1);
  CHECK(quads[0].blend == EffectBlend::Opaque);
  // 115 * 260 >> 7 = 233: 33; 115 * -300 >> 7 = -270, + 280: -150; side 14.
  CHECK(quads[1].corners[0] == EffectScreenPoint{.x = 33, .y = -150});
  CHECK(quads[1].corners[3] == EffectScreenPoint{.x = 47, .y = -136});
  CHECK(quads[1].u == 96);
}
