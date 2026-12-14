#pragma once

#include <CoreError.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::weather {

// A rectangle of a map's background, in background pixels, where rain and snow do not fall: the
// ground under a roof or an eave.
struct ShelterRect {
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;

  [[nodiscard]] bool contains(float px, float py) const;
  friend bool operator==(const ShelterRect&, const ShelterRect&) = default;
};

// The sheltered rectangles of the maps that match the patterns (mapMatches).
struct WeatherShelter {
  std::vector<std::string> maps;
  std::vector<ShelterRect> rects;
};

// field/weather_shelters.yaml: where the rain and the snow stop under roofs. Only the look.
struct WeatherShelters {
  std::vector<WeatherShelter> shelters;

  // Every rectangle of the shelters that match a map.
  [[nodiscard]] std::vector<ShelterRect> of(std::string_view mapId) const;
};

[[nodiscard]] core::Result<WeatherShelters> parseWeatherShelters(std::string_view yaml);
[[nodiscard]] core::Result<WeatherShelters>
loadWeatherShelters(const assets::VirtualFileSystem& files);

} // namespace dwe::game::weather
