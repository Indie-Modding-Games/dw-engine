#include "field/weather/WeatherDrift.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "field/weather/WeatherNoise.hpp"
#include "field/weather/WeatherParticles.hpp"

namespace dwe::app {

float wrap(float value, float span) {
  const float wrapped = std::fmod(value, span);
  return wrapped < 0.0F ? wrapped + span : wrapped;
}

WeatherCount countOf(float perScreen, float width, float strength) {
  constexpr float OriginalWidth = 320.0F;
  const float count = std::max(perScreen * (width / OriginalWidth) * strength, 0.0F);
  const float whole = std::floor(count);
  return {.whole = static_cast<std::size_t>(whole) + (count > whole ? 1U : 0U),
          .last = count > whole ? count - whole : 1.0F};
}

float shownOf(const WeatherCount& count, std::size_t n) {
  return n + 1 == count.whole ? count.last : 1.0F;
}

glm::vec2 driftAt(std::uint64_t i, const WeatherDrift& drift, glm::vec2 span,
                  const WeatherFrame& frame, float seconds) {
  constexpr float Tau = 2.0F * std::numbers::pi_v<float>;
  return {wrap((weatherNoise(i, 0, 6) * span.x) + (drift.across * drift.depth * seconds) +
                   (drift.sway * std::sin((Tau * drift.swayRate * seconds) + drift.phase)) -
                   (frame.scroll.x * drift.depth),
               span.x) -
              WeatherMargin,
          wrap((weatherNoise(i, 0, 7) * span.y) + (drift.down * seconds) -
                   (frame.scroll.y * drift.depth),
               span.y) -
              WeatherMargin};
}

} // namespace dwe::app
