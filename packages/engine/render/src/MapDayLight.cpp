#include <MapDayLight.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace dwe::render {

namespace {

// Hours a change of light takes, half of them before the hour the time of day starts at.
constexpr double Change = 2.0;
// The dawn goes through the dusk's picture between the night's and the day's.
constexpr double Dawn = 3.0;
constexpr std::int64_t MoonDays = 16;
constexpr double DuskClouds = 0.5;
constexpr assets::PerHour<double> Haze{0.4, 0.55, 0.45};
constexpr double DawnHaze = 0.9;

constexpr glm::vec3 FirstLight{0.9F, 0.98F, 1.12F};
constexpr glm::vec3 Sunrise{1.06F, 1.0F, 0.9F};
constexpr glm::vec3 NoMoon{0.86F, 0.9F, 0.98F};
constexpr glm::vec3 FullMoon{1.06F, 1.1F, 1.15F};

double smooth(double from, double to, double at) {
  const double way = std::clamp((at - from) / (to - from), 0.0, 1.0);
  return way * way * (3.0 - (2.0 * way));
}

} // namespace

float moonOf(std::int64_t day) {
  const double turn = static_cast<double>(day % MoonDays) / static_cast<double>(MoonDays);
  return static_cast<float>(0.5 + (0.5 * std::cos(turn * 2.0 * std::numbers::pi)));
}

MapDayLight mapDayLight(double hour, std::int64_t day, const TimeOfDaySchedule& schedule) {
  const double dawn = schedule.dayStart;
  const double dusk = schedule.duskStart;
  const double night = schedule.nightStart;
  const double half = Change * 0.5;
  MapDayLight light;
  if (hour < (dawn + dusk) * 0.5) {
    const double left = smooth(dawn - (Dawn * 0.5), dawn, hour);
    const double come = smooth(dawn, dawn + (Dawn * 0.5), hour);
    light.hours = {come, left - come, 1.0 - left};
    light.tint = glm::mix(
        glm::vec3{1.0F},
        glm::mix(FirstLight, Sunrise, static_cast<float>(smooth(dawn - half, dawn + half, hour))),
        static_cast<float>(light.hours[1]));
    light.evening = static_cast<float>(1.0 - smooth(dawn - half, dawn + half, hour));
  } else {
    const double left = smooth(dusk - half, dusk + half, hour);
    const double come = smooth(night - half, night + half, hour);
    light.hours = {1.0 - left, left - come, come};
    light.evening = static_cast<float>(
        std::clamp((hour - ((dusk + night) * 0.5)) / ((night - dusk) * 0.5), 0.0, 1.0));
  }
  // The night after midnight is the one that began the day before.
  const float moon = moonOf(hour < dawn + Dawn ? day + MoonDays - 1 : day);
  const auto [byDay, byDusk, byNight] = light.hours;
  light.tint *=
      glm::mix(glm::vec3{1.0F}, glm::mix(NoMoon, FullMoon, moon), static_cast<float>(byNight));
  light.moon = moon * static_cast<float>(byNight);
  light.moonlight = static_cast<float>(byNight);
  light.clouds = static_cast<float>(byDay + (DuskClouds * byDusk));
  const double duskHaze = hour < (dawn + dusk) * 0.5 ? DawnHaze : Haze[1];
  light.haze = static_cast<float>((Haze[0] * byDay) + (duskHaze * byDusk) + (Haze[2] * byNight));
  return light;
}

} // namespace dwe::render
