#pragma once

#include <CoreMath.hpp>
#include <MapBillboards.hpp>
#include <RenderSceneLight.hpp>

#include <cstddef>
#include <optional>

namespace dwe::render {

// A character standing on the field, for its shadows: the point under it and its species' radius
// (the original's species table).
struct ShadowCaster {
  glm::vec3 feet{0.0F};
  float radius = 0.0F;
};

// The same one as its shadow falls on the floor below: right under it, and smaller the higher it
// is.
[[nodiscard]] ShadowCaster casterOver(const ShadowCaster& caster, float floor);

// The round spot the shadows are drawn with: a billboard texture (MapBillboards::addTexture,
// ETCDAT/SPOT256.TIM) and its rectangle in texels.
struct ShadowSpot {
  std::size_t texture = 0;
  glm::vec2 texel{0.0F};
  glm::vec2 texels{0.0F};
};

// How dark the original's shadow is: drop_shadow.c: renderDropShadow subtracts the spot with the
// colour 0x30 over 0x80.
inline constexpr float RoundShadowShade = 0x30 / 128.0F;

// The original's shadow under a character (drop_shadow.c: renderDropShadow): a square of twice the
// radius on each side, flat at the feet's height and centred under them, the spot subtracted.
MapBillboard roundShadow(const ShadowCaster& caster, const ShadowSpot& spot);

// An improvement over it (the option «Sombras», sun): a softer shadow stretched from the feet the
// way the sun casts it (sunAt), as wide as the character and as long as the sun says; nothing
// when the sun casts none. Drawn with the round one, which stays under the feet.
std::optional<MapBillboard> sunShadow(const ShadowCaster& caster, const SunShadow& sun,
                                      const ShadowSpot& spot);

// A shadow on a finished picture (assets::MapImages::finished): it darkens the floor in proportion.
// Subtracted, as on the original's bright maps, it turns a dark floor into a black hole.
// `sunlight`, 0 to 1, is how strong the sun is: without it the shadow is the darker one of the
// original's nights.
MapBillboard shadowOnPicture(MapBillboard shadow, float sunlight = 1.0F);

} // namespace dwe::render
