#pragma once

#include <CoreMath.hpp>
#include <MapHours.hpp>
#include <RenderMapScene.hpp>

#include <cstdint>

// The light of a renewed map through the day (docs/formats/map-layers.md), an improvement: the
// original only changes its palettes at the hours a time of day starts. Nothing here changes a
// rule.
namespace dwe::render {

struct MapDayLight {
  // How much of the picture of each hour is shown.
  assets::PerHour<double> hours{1.0, 0.0, 0.0};
  // What everything is multiplied by: a dawn cooler than the dusk it borrows, and the moon.
  glm::vec3 tint{1.0F};
  // How far the evening has gone, 0 by day to 1 at night: each lamp is lit from a moment of it on.
  float evening = 0.0F;
  // The moon on the water, and the shadows of the clouds on the ground, 0 to 1.
  float moon = 0.0F;
  float clouds = 0.0F;
  // The haze over the far ground, 0 to 1: the most at dawn.
  float haze = 0.0F;
  // How far the characters are in the light of the moon, 0 to 1.
  float moonlight = 0.0F;

  bool operator==(const MapDayLight&) const = default;
};

// How much of the moon is lit on the night that begins on this day, 0 to 1: the first is full.
[[nodiscard]] float moonOf(std::int64_t day);

// The light at `hour` (fractional, 0-24) of a day counted from the first.
[[nodiscard]] MapDayLight mapDayLight(double hour, std::int64_t day,
                                      const TimeOfDaySchedule& schedule);

} // namespace dwe::render
