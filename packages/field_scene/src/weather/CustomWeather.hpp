#pragma once

#include <WeatherKinds.hpp>

#include <vector>

#include "WeatherParticles.hpp"

namespace dwe::app {

// A pack's custom weather drawn at a strength from 0 to 1 (game::weather::CustomWeatherKind): its
// veil over the area and its particles falling and drifting like snow, fainter at night. Its look
// (clouds, rain, fog...) is drawn by weatherQuads from customLook.
[[nodiscard]] std::vector<WeatherQuad> customQuads(const game::weather::CustomWeatherKind& kind,
                                                   float strength, const WeatherFrame& frame);

} // namespace dwe::app
