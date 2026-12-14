// Reduce flashes on a technique's screen quads (apps/docs/modules/apps/game.md, «Reduce flashes»).

#include <EffectShapes.hpp>

#include <doctest/doctest.h>

#include <cstdint>

#include "battle/EffectPrims.hpp"

using dwe::app::reducedFlash;
using dwe::game::battle::EffectBlend;
using dwe::game::battle::EffectScreenQuad;

namespace {

EffectScreenQuad veil(std::int32_t width, std::int32_t height, EffectBlend blend,
                      std::int32_t grey) {
  EffectScreenQuad quad;
  quad.textured = false;
  quad.blend = blend;
  quad.color = {.x = grey, .y = grey, .z = grey};
  quad.corners = {{{.x = -width / 2, .y = -height / 2},
                   {.x = width / 2, .y = -height / 2},
                   {.x = -width / 2, .y = height / 2},
                   {.x = width / 2, .y = height / 2}}};
  return quad;
}

} // namespace

TEST_CASE("reduce flashes adds only a quarter of a technique's whole-screen flash") {
  CHECK(reducedFlash(veil(320, 240, EffectBlend::Add, 255)).blend == EffectBlend::AddQuarter);
  CHECK(reducedFlash(veil(400, 240, EffectBlend::Opaque, 255)).blend == EffectBlend::AddQuarter);
  CHECK(reducedFlash(veil(320, 240, EffectBlend::Add, 255)).color ==
        veil(320, 240, EffectBlend::Add, 255).color);
}

TEST_CASE("reduce flashes leaves dark veils, fades, small quads and textured ones as they are") {
  const EffectScreenQuad dark = veil(320, 240, EffectBlend::Opaque, 20);
  CHECK(reducedFlash(dark) == dark);
  const EffectScreenQuad fade = veil(320, 240, EffectBlend::Subtract, 255);
  CHECK(reducedFlash(fade) == fade);
  const EffectScreenQuad spark = veil(64, 64, EffectBlend::Add, 255);
  CHECK(reducedFlash(spark) == spark);
  EffectScreenQuad textured = veil(320, 240, EffectBlend::Add, 255);
  textured.textured = true;
  CHECK(reducedFlash(textured) == textured);
}
