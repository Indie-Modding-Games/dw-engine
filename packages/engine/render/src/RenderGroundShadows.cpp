#include <RenderGroundShadows.hpp>

#include <cmath>

namespace dwe::render {

namespace {

// The sun's shadow at its darkest, against the round one's: lighter, so the two overlap softly at
// the feet.
constexpr float SunShadowShade = RoundShadowShade * 0.7F;
// Its width in radii, and how far back under the feet it starts.
constexpr float SunShadowWidth = 1.5F;
constexpr float SunShadowTuck = 0.5F;
// Darkening takes a part of the floor's light: these take at the middle what subtracting takes from
// the original's grass, seven tenths of it by day and more at night.
constexpr float PictureShadowGain = 2.0F;
constexpr float PictureNightShadowGain = 3.0F;
// How high above the floor a shadow is half its size.
constexpr float HalfShadowHeight = 1500.0F;

} // namespace

ShadowCaster casterOver(const ShadowCaster& caster, float floor) {
  const float above = caster.feet.y - floor;
  if (above <= 0.0F) {
    return caster;
  }
  return {.feet = {caster.feet.x, floor, caster.feet.z},
          .radius = caster.radius * HalfShadowHeight / (HalfShadowHeight + above)};
}

MapBillboard roundShadow(const ShadowCaster& caster, const ShadowSpot& spot) {
  return {.centre = caster.feet,
          .size = glm::vec2{2.0F * caster.radius},
          .flat = true,
          .texture = spot.texture,
          .texel = spot.texel,
          .texels = spot.texels,
          .blend = assets::SpriteBlend::Subtract,
          .color = glm::vec3{RoundShadowShade}};
}

std::optional<MapBillboard> sunShadow(const ShadowCaster& caster, const SunShadow& sun,
                                      const ShadowSpot& spot) {
  if (sun.strength <= 0.0F || sun.length <= 0.0F || caster.radius <= 0.0F) {
    return std::nullopt;
  }
  const float length = sun.length * caster.radius;
  const float reach = (length * 0.5F) - (SunShadowTuck * caster.radius);
  const glm::vec3 direction{sun.direction.x, 0.0F, sun.direction.y};
  return MapBillboard{.centre = caster.feet + (direction * reach),
                      .size = {length, SunShadowWidth * caster.radius},
                      .flat = true,
                      .texture = spot.texture,
                      .texel = spot.texel,
                      .texels = spot.texels,
                      .blend = assets::SpriteBlend::Subtract,
                      .color = glm::vec3{SunShadowShade * sun.strength},
                      .turn = std::atan2(sun.direction.y, sun.direction.x)};
}

MapBillboard shadowOnPicture(MapBillboard shadow, float sunlight) {
  shadow.blend = assets::SpriteBlend::Darken;
  shadow.color *= std::lerp(PictureNightShadowGain, PictureShadowGain, sunlight);
  return shadow;
}

} // namespace dwe::render
