#pragma once

#include <glm/vec3.hpp>

namespace dwe::game::weather {
struct WeatherLook;
}

namespace dwe::app {

// How the weather shown changes the field's light: clouds and storms lower the sun on the models
// and fade its shadows, and a storm makes the models a little darker and cooler. Clear weather
// leaves both as they are.
struct WeatherLight {
  glm::vec3 models{1.0F};
  float sunShadow = 1.0F;

  [[nodiscard]] bool near(const WeatherLight& other) const;
};

[[nodiscard]] WeatherLight weatherLight(const game::weather::WeatherLook& look);

} // namespace dwe::app
