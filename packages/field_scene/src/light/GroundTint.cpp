#include "light/GroundTint.hpp"

#include <CoreMath.hpp>
#include <MapGroundLight.hpp>
#include <MapRenderer.hpp>

#include "scene/FieldCore.hpp"

namespace dwe::app {

GroundTint groundTint(const FieldCore& core, glm::vec3 feet) {
  if (core.frame.groundLit <= 0.0F) {
    return {};
  }
  const glm::vec3 ground = core.mapRenderer->scenery().groundLight(feet).value_or(glm::vec3{1.0F});
  const glm::vec3 light = glm::mix(glm::vec3{1.0F}, render::modelLight(ground, core.frame.fightLit),
                                   core.frame.groundLit);
  return {.tint = {light, 1.0F}, .pale = render::modelPaleness(light)};
}

} // namespace dwe::app
