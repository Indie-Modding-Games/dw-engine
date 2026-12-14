#pragma once

#include <CoreError.hpp>
#include <VirtualFileSystem.hpp>
#include <WeatherClimate.hpp>
#include <WeatherLook.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::weather {

// A flat colour over the map under a custom weather.
struct CustomVeil {
  std::array<float, 3> colour{1.0F, 1.0F, 1.0F};
  float alpha = 0.0F;
  bool additive = false;
};

// The shape a custom weather's particles are drawn with (field_scene's WeatherShape).
enum class CustomShape : std::uint8_t { Dot, Streak, Leaf, Petal };

// A custom weather's falling particles, in the original's pixels and seconds.
struct CustomParticles {
  CustomShape shape = CustomShape::Dot;
  std::array<float, 3> colour{1.0F, 1.0F, 1.0F};
  float alpha = 0.8F;
  // How many per the original's screen width (320 pixels) at full strength.
  float perScreen = 40.0F;
  float size = 2.0F;
  float fall = 20.0F;
  float drift = 0.0F;
  float sway = 0.0F;
};

// A weather a pack defines as data (field/weather_kinds.yaml): its look (the fields of a base
// weather's WeatherLook), an optional veil, falling particles and a sound loop. It shows on the
// maps it lists in place of the base kind it dresses, or where --weather forces it; the rolls, the
// forecast and every rule keep the base kind. Only the look.
struct CustomWeatherKind {
  std::string id;
  std::optional<WeatherKind> dresses;
  std::vector<std::string> maps;
  WeatherLook look;
  std::optional<CustomVeil> veil;
  std::optional<CustomParticles> particles;
  std::optional<std::string> sound;
};

struct WeatherKinds {
  std::vector<CustomWeatherKind> kinds;

  [[nodiscard]] const CustomWeatherKind* named(std::string_view id) const;
  // The custom weather drawn on a map in place of a base kind, if any.
  [[nodiscard]] const CustomWeatherKind* dressing(WeatherKind kind, std::string_view mapId) const;
};

// Whether a name can be a custom weather's id: lowercase letters, digits and _, and not a base
// weather's name.
[[nodiscard]] bool customWeatherId(std::string_view name);

// The look a custom weather shows at a strength from 0 to 1: each of its look's fields scaled.
[[nodiscard]] WeatherLook customLook(const CustomWeatherKind& kind, float strength);

[[nodiscard]] core::Result<WeatherKinds> parseWeatherKinds(std::string_view yaml);
[[nodiscard]] core::Result<WeatherKinds> loadWeatherKinds(const assets::VirtualFileSystem& files);

} // namespace dwe::game::weather
