#include "light/GroundTint.hpp"

#include <CoreMath.hpp>
#include <MapGroundLight.hpp>
#include <MapLiving.hpp>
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

GroundTint characterTint(const FieldCore& core, glm::vec3 feet) {
  GroundTint ground = groundTint(core, feet);
  const render::MapDayLight* moment = core.mapRenderer->living().shownLight();
  if (moment == nullptr || moment->moonlight <= 0.0F || core.frame.groundLit <= 0.0F) {
    return ground;
  }
  const float night = moment->moonlight * core.frame.groundLit;
  ground.tint = {render::nightLight(glm::vec3{ground.tint}, night, core.frame.fightLit), 1.0F};
  ground.rim = night * render::rimSide(core.mapRenderer->scenery().lampSide(feet));
  return ground;
}

} // namespace dwe::app
