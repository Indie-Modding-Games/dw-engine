#include "death/death/DeathCamera.hpp"

#include <dwe/core/math.hpp>
#include <dwe/core/original_math.hpp>
#include <dwe/render/camera.hpp>
#include <dwe/render/map_camera.hpp>

#include <cmath>
#include <numbers>

#include "death/death/DeathStage.hpp"
#include "evolution/scene/EvolutionEffects.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {
namespace {

// DOOA_updateCutsceneCamera and DOOA_getOrbitPosition: the camera stands height * 5 + 1200 away at
// the partner's facing plus 0x638, 400 plus twice the height over half its height, and ends with
// VIEWPORT_DISTANCE 1000 and the picture lerp(0, 20, 0, 200, height) lower.
constexpr std::int32_t OrbitTurn = 0x638;
constexpr float OrbitPerHeight = 5.0F;
constexpr float OrbitDistance = 1200.0F;
constexpr float OrbitRise = 400.0F;
constexpr float OrbitFocalLength = 1000.0F;
constexpr std::int32_t OrbitDropMax = 20;
constexpr std::int32_t OrbitDropHeight = 200;

// A projection centred on the screen, moved right and down by the original's pixels (the drawing
// offset away from 160, 120), at the projection distance `focalLength`.
glm::mat4 centredProjection(const render::MapCamera& map, float focalLength, std::int32_t offsetX,
                            float offsetY) {
  const glm::vec2 visible = map.visibleSize();
  const glm::vec2 viewport = map.viewportSize();
  const float fovY = 2.0F * std::atan((visible.y / 2.0F) / focalLength);
  // DRAWING_OFFSET_X right of the screen's centre moves the picture right and DRAWING_OFFSET_Y
  // below it moves the picture down (clip space Y is down).
  return glm::translate(glm::mat4{1.0F}, glm::vec3{2.0F * static_cast<float>(offsetX) / visible.x,
                                                   2.0F * offsetY / visible.y, 0.0F}) *
         render::perspective(fovY, viewport.x / viewport.y, render::MapNearClip,
                             render::MapFarClip);
}

DeathCameraView viewOf(const render::MapCamera& map, const glm::mat4& projection) {
  return {.eye = map.desc().eye,
          .target = map.desc().target,
          .projection = projection,
          .focalLength = map.desc().focalLength};
}

} // namespace

void DeathCamera::captureMap(const FieldFeature& scene) {
  const render::MapCamera& map = scene.parts().view.camera.mapCamera();
  start_ = viewOf(map, map.projection());
}

void DeathCamera::captureCentred(const FieldFeature& scene, std::int32_t offsetX) {
  const render::MapCamera& map = scene.parts().view.camera.mapCamera();
  start_ = viewOf(map, centredProjection(map, map.desc().focalLength, offsetX, 0.0F));
}

void DeathCamera::lookFromStart(DeathStage& stage) {
  stage.stage().camera =
      render::Camera{.view = glm::lookAt(start_.eye, start_.target, glm::vec3{0.0F, 1.0F, 0.0F}),
                     .projection = start_.projection,
                     .viewport = {}};
  focal_ = start_.focalLength;
}

void DeathCamera::move(DeathStage& stage, glm::vec3 feet, float yaw, std::int32_t start,
                       std::int32_t end, std::int32_t frame) {
  // DOOA_updateCutsceneCamera: out of its frames it leaves the camera as it is. The first half
  // turns the view to the partner and centres the picture; the second moves the eye round it,
  // lowers the picture and brings the projection distance to 1000.
  if (frame < start || frame > end) {
    return;
  }
  const float height = stage.partnerHeight();
  const glm::vec3 target = feet + glm::vec3{0.0F, height / 2.0F, 0.0F};
  const float distance = (height * OrbitPerHeight) + OrbitDistance;
  const float angle = (static_cast<float>(OrbitTurn) * 2.0F * std::numbers::pi_v<float> /
                       static_cast<float>(core::OriginalAnglePerTurn)) -
                      yaw;
  const glm::vec3 eye =
      target +
      core::fromOriginalAxes({distance * std::sin(angle), 0.0F, distance * std::cos(angle)}) +
      glm::vec3{0.0F, OrbitRise + (2.0F * height), 0.0F};
  const std::int32_t mid = (start + end) / 2;
  DeathCameraView shown = start_;
  float recentre = 1.0F;
  float drop = 0.0F;
  if (frame <= mid) {
    const float t =
        mid > start ? static_cast<float>(frame - start) / static_cast<float>(mid - start) : 1.0F;
    shown.target = glm::mix(start_.target, target, t);
    recentre = t;
  } else {
    const float t = static_cast<float>(frame - mid) / static_cast<float>(end - mid);
    shown.eye = glm::mix(start_.eye, eye, t);
    shown.target = target;
    const std::int32_t lower =
        originalLerp(0, OrbitDropMax, 0, OrbitDropHeight, static_cast<std::int32_t>(height));
    drop = static_cast<float>(originalLerp(0, lower, mid, end, frame));
    shown.focalLength = glm::mix(start_.focalLength, OrbitFocalLength, t);
  }
  const glm::mat4 centred = centredProjection(stage.desc().scene->parts().view.camera.mapCamera(),
                                              shown.focalLength, 0, drop);
  const glm::mat4 projection = (start_.projection * (1.0F - recentre)) + (centred * recentre);
  const glm::mat4 view = glm::lookAt(shown.eye, shown.target, glm::vec3{0.0F, 1.0F, 0.0F});
  stage.stage().camera = render::Camera{.view = view, .projection = projection, .viewport = {}};
  focal_ = shown.focalLength;
}

} // namespace dwe::app
