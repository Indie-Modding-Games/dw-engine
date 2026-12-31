#include <MapLayerImages.hpp>

#include <map/LightPictures.hpp>

#include <cstddef>

namespace dwe::render {

glm::vec4 texel(const assets::Image& image, glm::vec2 place) {
  constexpr std::size_t Channels = 4;
  const glm::vec2 size{image.width, image.height};
  const auto at = glm::uvec2{glm::clamp(place * size, glm::vec2{0.0F}, size - 1.0F)};
  const std::size_t first = ((std::size_t{at.y} * image.width) + at.x) * Channels;
  glm::vec4 value{0.0F};
  for (std::size_t channel = 0; channel < Channels; ++channel) {
    value[static_cast<glm::length_t>(channel)] =
        static_cast<float>(image.pixels[first + channel]) / 255.0F;
  }
  return value;
}

glm::vec3 relit(glm::vec3 day, const assets::Image& light, float top, glm::vec2 place) {
  const glm::vec3 value{texel(light, place)};
  return glm::clamp(((day + assets::RelightOffset) * top * value * value) - assets::RelightOffset,
                    0.0F, 1.0F);
}

} // namespace dwe::render
