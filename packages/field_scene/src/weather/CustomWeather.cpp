#include "weather/CustomWeather.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

#include "weather/WeatherDrift.hpp"
#include "weather/WeatherNoise.hpp"

namespace dwe::app {

namespace {

using game::weather::CustomParticles;
using game::weather::CustomShape;

// The particles' own salt, so a custom weather never falls in step with the snow.
constexpr std::uint64_t CustomSalt = 40;

WeatherShape shapeOf(CustomShape shape) {
  switch (shape) {
  case CustomShape::Streak:
    return WeatherShape::Streak;
  case CustomShape::Leaf:
    return WeatherShape::Leaf;
  case CustomShape::Petal:
    return WeatherShape::Petal;
  case CustomShape::Dot:
    break;
  }
  return WeatherShape::Dot;
}

glm::vec2 window(const WeatherFrame& frame, glm::vec2 point) {
  return frame.areaOrigin + (point * frame.scale);
}

WeatherQuad particle(const WeatherFrame& frame, const CustomParticles& look, glm::vec2 at,
                     float size, glm::vec4 colour) {
  WeatherQuad quad{.color = colour, .shape = shapeOf(look.shape)};
  if (look.shape == CustomShape::Streak) {
    const glm::vec2 tail =
        at - (glm::normalize(glm::vec2{look.drift, std::max(look.fall, 1.0F)}) * (size * 4.0F));
    const glm::vec2 from = window(frame, tail);
    const glm::vec2 to = window(frame, at);
    const float half = std::max(frame.scale * size * 0.25F, 0.75F);
    const glm::vec2 along = to - from;
    const float length = std::max(glm::length(along), 0.001F);
    const glm::vec2 across = glm::vec2{-along.y, along.x} / length * half;
    quad.corners = {from - across, from + across, to - across, to + across};
    return quad;
  }
  const glm::vec2 half{size};
  quad.corners = {window(frame, at - half), window(frame, at + glm::vec2{half.x, -half.y}),
                  window(frame, at + glm::vec2{-half.x, half.y}), window(frame, at + half)};
  return quad;
}

} // namespace

std::vector<WeatherQuad> customQuads(const game::weather::CustomWeatherKind& kind, float strength,
                                     const WeatherFrame& frame) {
  std::vector<WeatherQuad> quads;
  const float shown = std::clamp(strength, 0.0F, 1.0F);
  if (shown <= 0.0F || frame.scale <= 0.0F || frame.areaSize.x <= 0.0F ||
      frame.areaSize.y <= 0.0F) {
    return quads;
  }
  const float daylight = std::clamp(frame.daylight, 0.0F, 1.0F);
  const float lit = 0.45F + (0.55F * daylight);
  if (kind.veil && kind.veil->alpha > 0.0F) {
    const auto& [r, g, b] = kind.veil->colour;
    WeatherQuad veil{.color = glm::vec4{glm::vec3{r, g, b} * lit, kind.veil->alpha * shown},
                     .blend = kind.veil->additive ? WeatherBlendMode::Additive
                                                  : WeatherBlendMode::Alpha};
    veil.corners = {frame.areaOrigin, frame.areaOrigin + glm::vec2{frame.areaSize.x, 0.0F},
                    frame.areaOrigin + glm::vec2{0.0F, frame.areaSize.y},
                    frame.areaOrigin + frame.areaSize};
    quads.push_back(veil);
  }
  if (!kind.particles) {
    return quads;
  }
  const CustomParticles& look = *kind.particles;
  const float width = frame.areaSize.x / frame.scale;
  const float height = frame.areaSize.y / frame.scale;
  const glm::vec2 span{width + (2.0F * WeatherMargin), height + (2.0F * WeatherMargin)};
  const WeatherCount count = countOf(look.perScreen, width, shown);
  const auto seconds = static_cast<float>(std::fmod(frame.seconds, 86400.0));
  const auto& [r, g, b] = look.colour;
  constexpr float Tau = 2.0F * std::numbers::pi_v<float>;
  for (std::size_t i = 0; i < count.whole; ++i) {
    const float depth = 0.6F + (0.6F * weatherNoise(i, CustomSalt, 1));
    const glm::vec2 at = driftAt(i,
                                 {.across = look.drift,
                                  .down = look.fall * depth,
                                  .sway = look.sway * weatherNoise(i, CustomSalt, 2),
                                  .swayRate = 0.2F + (0.4F * weatherNoise(i, CustomSalt, 3)),
                                  .phase = weatherNoise(i, CustomSalt, 4) * Tau,
                                  .depth = depth},
                                 span, frame, seconds);
    const glm::vec4 colour{glm::vec3{r, g, b} * lit, look.alpha * shownOf(count, i)};
    quads.push_back(particle(frame, look, at, look.size * depth, colour));
  }
  return quads;
}

} // namespace dwe::app
