#pragma once

#include <glm/vec2.hpp>

#include <cstddef>
#include <cstdint>

namespace dwe::app {

struct WeatherFrame;

// Particles wrap around a field this much wider than the area on every side, so they appear and
// vanish off screen.
inline constexpr float WeatherMargin = 24.0F;

// The number of particles for a strength, and how visible the last one is, so a fade adds and
// removes them one by one without popping.
struct WeatherCount {
  std::size_t whole = 0;
  float last = 0.0F;
};

// How a particle drifts: sideways and down (per second, before its depth), its sway and its depth.
struct WeatherDrift {
  float across = 0.0F;
  float down = 0.0F;
  float sway = 0.0F;
  float swayRate = 0.0F;
  float phase = 0.0F;
  float depth = 1.0F;
};

// `value` wrapped into [0, span).
[[nodiscard]] float wrap(float value, float span);
// Particle counts are per the original's screen width (320 pixels).
[[nodiscard]] WeatherCount countOf(float perScreen, float width, float strength);
// How much of particle `n` shows: the last one of a fraction fades with it.
[[nodiscard]] float shownOf(const WeatherCount& count, std::size_t n);
// Where a drifting particle is on the screen, wrapped round it with the margin.
[[nodiscard]] glm::vec2 driftAt(std::uint64_t i, const WeatherDrift& drift, glm::vec2 span,
                                const WeatherFrame& frame, float seconds);

} // namespace dwe::app
