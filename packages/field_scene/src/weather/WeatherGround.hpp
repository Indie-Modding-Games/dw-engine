#pragma once

#include <vector>

#include "WeatherParticles.hpp"

namespace dwe::game::weather {
struct WeatherLook;
}

namespace dwe::render {
struct MapGrade;
}

namespace dwe::app {

// How wet and how snowed on the ground looks, 0 to 1: it gets wet while it rains and dries after,
// snow piles up while it snows and melts after (faster in the rain). Only the look: nothing in the
// game reads it.
struct GroundCover {
  float wet = 0.0F;
  float snow = 0.0F;

  [[nodiscard]] bool bare() const { return wet <= 0.0F && snow <= 0.0F; }
};

inline constexpr double WettingSeconds = 20.0;
inline constexpr double DryingSeconds = 90.0;
inline constexpr double SnowingSeconds = 60.0;
inline constexpr double MeltingSeconds = 150.0;

// The ground as it is after a long while of this weather: shown at once when the weather is.
[[nodiscard]] GroundCover settledGround(const game::weather::WeatherLook& look);

// The ground `seconds` of weather animation later under the weather shown.
[[nodiscard]] GroundCover advanceGround(GroundCover cover, const game::weather::WeatherLook& look,
                                        double seconds);

// The scenery's grade with the ground's cover over it: wet is darker and a little richer, snow
// paler and greyer (gentler at night, like the season's lift).
[[nodiscard]] render::MapGrade groundGrade(render::MapGrade grade, GroundCover cover,
                                           float daylight);

// The cover's quads over the area, under the falling rain and snow: a cool sheen on the wet ground
// and a white blanket of snow, both on the lower, nearer part of the picture.
[[nodiscard]] std::vector<WeatherQuad> groundQuads(GroundCover cover, const WeatherFrame& frame);

} // namespace dwe::app
