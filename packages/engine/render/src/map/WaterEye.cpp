#include <MapCamera.hpp>
#include <MapWater.hpp>

#include <map/WaterEye.hpp>

#include <algorithm>

namespace dwe::render {

WaterEye WaterEye::of(const MapCamera& camera, float level) {
  const MapCameraDesc& desc = camera.desc();
  // Across the picture and away from the eye, level: the axes of the water.
  const glm::mat3 toWorld = glm::transpose(glm::mat3{camera.view()});
  const glm::vec3 right = toWorld[0];
  const glm::vec3 away = glm::normalize(glm::cross(glm::vec3{0.0F, 1.0F, 0.0F}, right));
  const auto axes = [&](glm::vec3 way) {
    return glm::vec3{glm::dot(way, right), -way.y, glm::dot(way, away)};
  };
  const glm::vec3 eye = axes(desc.eye) / assets::WaterUnit;
  const glm::vec2 middle = desc.backgroundSize * 0.5F;
  return {.place = {eye.x, eye.z},
          .height = -eye.y - level,
          .first =
              axes(toWorld * glm::vec3{-middle.x, middle.y, -desc.focalLength}) / desc.focalLength,
          .across = axes(toWorld[0]) / desc.focalLength,
          .down = axes(-toWorld[1]) / desc.focalLength};
}

glm::vec3 WaterEye::ray(glm::vec2 pixel) const {
  return first + (across * pixel.x) + (down * pixel.y);
}

glm::vec2 WaterEye::on(glm::vec2 pixel) const {
  constexpr float Horizon = 0.02F;
  const glm::vec3 way = ray(pixel);
  return place + (glm::vec2{way.x, way.z} * (height / std::max(way.y, Horizon)));
}

} // namespace dwe::render
