#include "weather/WeatherLight.hpp"

#include <WeatherLook.hpp>

#include <glm/common.hpp>
#include <glm/vector_relational.hpp>

#include <algorithm>
#include <cmath>

namespace dwe::app {

namespace {

constexpr float CloudDims = 0.15F;
constexpr float StormDims = 0.08F;
constexpr glm::vec3 StormCools{0.08F, 0.05F, 0.0F};
constexpr float CloudHidesSun = 0.85F;
constexpr float RainHidesSun = 0.5F;
constexpr float NearEnough = 0.004F;

} // namespace

bool WeatherLight::near(const WeatherLight& other) const {
  return glm::all(glm::lessThan(glm::abs(models - other.models), glm::vec3{NearEnough})) &&
         std::abs(sunShadow - other.sunShadow) < NearEnough;
}

WeatherLight weatherLight(const game::weather::WeatherLook& look) {
  const float cover = std::clamp(look.cloudCover, 0.0F, 1.0F);
  const float storm = std::clamp(look.storm, 0.0F, 1.0F);
  const float wet = std::clamp(std::max(look.rain, look.snow), 0.0F, 1.0F);
  const float dim = 1.0F - (CloudDims * cover) - (StormDims * storm);
  const glm::vec3 models = glm::vec3{dim} * (glm::vec3{1.0F} - (StormCools * storm));
  const float hidden = std::max(CloudHidesSun * cover, RainHidesSun * wet);
  return {.models = glm::clamp(models, glm::vec3{0.0F}, glm::vec3{1.0F}),
          .sunShadow = std::clamp(1.0F - hidden, 0.0F, 1.0F)};
}

} // namespace dwe::app
