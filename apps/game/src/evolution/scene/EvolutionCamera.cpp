#include "evolution/scene/EvolutionCamera.hpp"

#include <dwe/core/math.hpp>
#include <dwe/render/camera.hpp>
#include <dwe/render/map_camera.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

#include "evolution/scene/EvolutionPrims.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {
namespace {

float progress(std::int32_t from, std::int32_t to, std::int32_t frame) {
  return std::clamp(static_cast<float>(frame - from) / static_cast<float>(to - from), 0.0F, 1.0F);
}

} // namespace

void EvolutionCamera::captureMap(const FieldFeature& scene) {
  const render::MapCamera& map = scene.parts().view.camera.mapCamera();
  map_ = {.eye = map.desc().eye,
          .target = map.desc().target,
          .projection = map.projection(),
          .focalLength = map.desc().focalLength};
  camera_ = {.eye = map_.eye, .target = map_.target};
  focalLength_ = map_.focalLength;
  drop_ = 0.0F;
  recentre_ = 0.0F;
}

void EvolutionCamera::close(const EvolutionRun& run, EvolutionSize size,
                            const FieldFeature& scene) {
  const game::evolution::EvolutionSceneRules& sceneRules = run.rules;
  const game::evolution::EvolutionSceneCamera& rules = sceneRules.camera;
  const std::int32_t frame = run.frame;
  if (frame > sceneRules.cameraMoveEnd) {
    turn(rules.angleStep, run, size, scene);
    return;
  }
  if (frame < sceneRules.dimFrames) {
    return;
  }
  orbitAngle_ = rules.startAngle;
  const EvolutionOrbit orbit = orbitAt(rules, size, scene);
  if (frame <= sceneRules.cameraAimEnd) {
    const float t = progress(sceneRules.dimFrames, sceneRules.cameraAimEnd, frame);
    camera_.target = glm::mix(map_.target, orbit.target, t);
    recentre_ = t;
    return;
  }
  const float t = progress(sceneRules.cameraAimEnd, sceneRules.cameraMoveEnd, frame);
  camera_.eye = glm::mix(map_.eye, orbit.eye, t);
  const std::int32_t drop =
      originalLerp(0, rules.maxDrop, 0, rules.dropHeight, static_cast<std::int32_t>(size.height));
  drop_ = static_cast<float>(
      originalLerp(0, drop, sceneRules.cameraAimEnd, sceneRules.cameraMoveEnd, frame));
  focalLength_ = glm::mix(map_.focalLength, static_cast<float>(rules.focalLength), t);
}

void EvolutionCamera::turn(std::int32_t step, const EvolutionRun& run, EvolutionSize size,
                           const FieldFeature& scene) {
  orbitAngle_ += step;
  camera_ = orbitAt(run.rules.camera, size, scene);
}

EvolutionOrbit EvolutionCamera::orbitAt(const game::evolution::EvolutionSceneCamera& rules,
                                        EvolutionSize size, const FieldFeature& scene) const {
  // EVL_calculateCameraVectors (evl.c:834) in the original's axes (Y down), turned into world
  // space: the camera looks at half the partner's height from its root, from `distance` away at the
  // orbit angle plus the partner's facing, raised by rise plus twice the height.
  const game::field::CharacterState partner = scene.field().partner();
  const float distance =
      (std::max(size.radius, size.height) * static_cast<float>(rules.distancePerSize)) +
      static_cast<float>(rules.distance);
  const float angle = (static_cast<float>(orbitAngle_) * 2.0F * std::numbers::pi_v<float> /
                       static_cast<float>(core::OriginalAnglePerTurn)) -
                      partner.yaw;
  const glm::vec3 target = partner.position + glm::vec3{0.0F, size.height / 2.0F, 0.0F};
  const glm::vec3 offset =
      core::fromOriginalAxes({distance * std::sin(angle), 0.0F, distance * std::cos(angle)});
  const glm::vec3 rise{0.0F, static_cast<float>(rules.rise) + (2.0F * size.height), 0.0F};
  return {.eye = target + offset + rise, .target = target};
}

void EvolutionCamera::show(FieldStage& stage, const FieldFeature& scene) const {
  const render::MapCamera& map = scene.parts().view.camera.mapCamera();
  const glm::vec2 visible = map.visibleSize();
  const glm::vec2 viewport = map.viewportSize();
  const float fovY = 2.0F * std::atan((visible.y / 2.0F) / focalLength_);
  // DRAWING_OFFSET_Y below the screen's centre moves the picture down (clip space Y is down).
  const glm::mat4 centred =
      glm::translate(glm::mat4{1.0F}, glm::vec3{0.0F, 2.0F * drop_ / visible.y, 0.0F}) *
      render::perspective(fovY, viewport.x / viewport.y, render::MapNearClip, render::MapFarClip);
  const glm::mat4 projection = (map_.projection * (1.0F - recentre_)) + (centred * recentre_);
  const glm::mat4 view = glm::lookAt(camera_.eye, camera_.target, glm::vec3{0.0F, 1.0F, 0.0F});
  stage.camera = render::Camera{.view = view, .projection = projection, .viewport = {}};
}

} // namespace dwe::app
