#include "weather/WeatherGround.hpp"

#include <MapColors.hpp>
#include <WeatherLook.hpp>

#include <glm/common.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace dwe::app {

namespace {

constexpr float WetDarkens = 0.16F;
constexpr float WetEnriches = 0.12F;
constexpr float SnowGreys = 0.4F;
constexpr float SnowLifts = 0.1F;
constexpr glm::vec3 SnowCools{0.96F, 0.98F, 1.04F};
constexpr glm::vec3 SheenColour{0.62F, 0.70F, 0.82F};
constexpr float SheenAlpha = 0.09F;
constexpr glm::vec3 SnowColour{0.94F, 0.96F, 1.0F};
constexpr float SnowAlpha = 0.22F;
// The cover's picture: the noise tile, still (puddles and drifts do not move), with the ground.
constexpr float CoverTile = 160.0F;
// The cover starts this far down the area (the far scenery and the sky stay bare).
constexpr float CoverFrom = 0.3F;

float approach(float from, float to, double seconds, double rising, double falling) {
  const double span = to > from ? rising : falling;
  const auto step = static_cast<float>(seconds / span);
  return to > from ? std::min(to, from + step) : std::max(to, from - step);
}

WeatherQuad coverQuad(const WeatherFrame& frame, glm::vec3 colour, float alpha,
                      WeatherBlendMode blend) {
  const float top = frame.areaSize.y * CoverFrom;
  WeatherQuad quad{.color = glm::vec4{colour, 1.0F},
                   .cornerAlpha = {0.0F, 0.0F, alpha, alpha},
                   .shape = WeatherShape::Fog,
                   .blend = blend};
  quad.corners = {
      frame.areaOrigin + glm::vec2{0.0F, top}, frame.areaOrigin + glm::vec2{frame.areaSize.x, top},
      frame.areaOrigin + glm::vec2{0.0F, frame.areaSize.y}, frame.areaOrigin + frame.areaSize};
  const glm::vec2 size = frame.areaSize / std::max(frame.scale, 1.0F);
  const glm::vec2 from = frame.scroll + glm::vec2{0.0F, size.y * CoverFrom};
  const glm::vec2 span{size.x, size.y * (1.0F - CoverFrom)};
  quad.uv = {from / CoverTile, (from + glm::vec2{span.x, 0.0F}) / CoverTile,
             (from + glm::vec2{0.0F, span.y}) / CoverTile, (from + span) / CoverTile};
  return quad;
}

} // namespace

GroundCover settledGround(const game::weather::WeatherLook& look) {
  const float rain = std::clamp(look.rain, 0.0F, 1.0F);
  return {.wet = rain, .snow = rain > 0.0F ? 0.0F : std::clamp(look.snow, 0.0F, 1.0F)};
}

GroundCover advanceGround(GroundCover cover, const game::weather::WeatherLook& look,
                          double seconds) {
  if (seconds <= 0.0) {
    return cover;
  }
  const float rain = std::clamp(look.rain, 0.0F, 1.0F);
  const float snow = std::clamp(look.snow, 0.0F, 1.0F);
  cover.wet = approach(cover.wet, rain, seconds, WettingSeconds, DryingSeconds);
  const double melting = rain > 0.0F ? MeltingSeconds / 2.0 : MeltingSeconds;
  cover.snow = approach(cover.snow, rain > 0.0F ? 0.0F : snow, seconds, SnowingSeconds, melting);
  return cover;
}

render::MapGrade groundGrade(render::MapGrade grade, GroundCover cover, float daylight) {
  const float wet = std::clamp(cover.wet, 0.0F, 1.0F);
  const float snow = std::clamp(cover.snow, 0.0F, 1.0F);
  const float light = 0.4F + (0.6F * std::clamp(daylight, 0.0F, 1.0F));
  grade.saturation *= (1.0F + (WetEnriches * wet)) * (1.0F - (SnowGreys * snow));
  grade.gain *= (1.0F - (WetDarkens * wet)) * glm::mix(glm::vec3{1.0F}, SnowCools, snow);
  grade.lift += SnowLifts * snow * light;
  return grade;
}

std::vector<WeatherQuad> groundQuads(GroundCover cover, const WeatherFrame& frame) {
  std::vector<WeatherQuad> quads;
  if (frame.scale <= 0.0F || frame.areaSize.x <= 0.0F || frame.areaSize.y <= 0.0F) {
    return quads;
  }
  const float daylight = std::clamp(frame.daylight, 0.0F, 1.0F);
  if (cover.wet > 0.0F) {
    quads.push_back(coverQuad(frame, SheenColour,
                              SheenAlpha * cover.wet * (0.3F + (0.7F * daylight)),
                              WeatherBlendMode::Additive));
  }
  if (cover.snow > 0.0F) {
    quads.push_back(coverQuad(frame, SnowColour * (0.45F + (0.55F * daylight)),
                              SnowAlpha * cover.snow, WeatherBlendMode::Alpha));
  }
  return quads;
}

} // namespace dwe::app
