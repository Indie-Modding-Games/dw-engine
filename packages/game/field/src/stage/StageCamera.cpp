#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <SceneComponents.hpp>
#include <StageCamera.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <numbers>

#include "motion/GroundMath.hpp"
#include "script_messages.hpp"

namespace dwe::game::field {

namespace {

// tamer.c: getMapRotation rounds the camera's heading to 512 of the original's 4096: an eighth of a
// turn.
constexpr float CameraHeadingStep = Turn / 8.0F;
// The ground directions at each eighth of a turn from +X toward +Z, exact so that straight moves
// stay on their line.
constexpr float Diagonal = std::numbers::sqrt2_v<float> / 2.0F;
constexpr std::array<glm::vec3, 8> HeadingDirections{{{1.0F, 0.0F, 0.0F},
                                                      {Diagonal, 0.0F, Diagonal},
                                                      {0.0F, 0.0F, 1.0F},
                                                      {-Diagonal, 0.0F, Diagonal},
                                                      {-1.0F, 0.0F, 0.0F},
                                                      {-Diagonal, 0.0F, -Diagonal},
                                                      {0.0F, 0.0F, -1.0F},
                                                      {Diagonal, 0.0F, -Diagonal}}};

} // namespace

void StageCamera::enter(const assets::MapCameraSetup& camera) {
  const glm::vec3 view =
      assets::toWorldPosition(camera.reference) - assets::toWorldPosition(camera.viewpoint);
  // tamer.c: tamerTickWalkingState adds the d-pad's direction to the camera's heading rounded to an
  // eighth of a turn (getMapRotation), so "up" goes the same way on every map with a camera turned
  // a little. The original rounds negative headings toward zero; this rounds to the nearest
  // (apps/docs/reference/field.md).
  const float heading =
      glm::length(ground(view)) > 0.0F ? std::atan2(view.z, view.x) : -Turn / 4.0F;
  const auto eighth = static_cast<std::size_t>((std::lround(heading / CameraHeadingStep) + 8) % 8);
  assert(eighth < HeadingDirections.size());
  forward_ = HeadingDirections[eighth];
  view_ = glm::length(ground(view)) > 0.0F ? glm::normalize(ground(view)) : ground(forward_);
  rest_.reset();
  whole_ = false;
}

void StageCamera::pan(glm::vec3 focus, float seconds) {
  const glm::vec3 from = scripted_.value_or(start());
  core::logDebug("{}", core::formatMessage(script_messages::Pan, focus.x, focus.z, seconds));
  scripted_ = from;
  pan_ = Pan{.from = from, .to = focus, .seconds = seconds, .elapsed = 0.0F};
}

void StageCamera::shift(glm::vec3 by) {
  scripted_ = scripted_.value_or(start()) + by;
}

void StageCamera::release() {
  scripted_.reset();
  pan_.reset();
  whole_ = false;
}

void StageCamera::tick(float seconds) {
  if (!pan_) {
    return;
  }
  pan_->elapsed += seconds;
  const float done = pan_->seconds > 0.0F ? std::min(pan_->elapsed / pan_->seconds, 1.0F) : 1.0F;
  scripted_ = pan_->from + (pan_->to - pan_->from) * done;
  if (done >= 1.0F) {
    pan_.reset();
  }
}

glm::vec3 StageCamera::start() const {
  return rest_.value_or(bodies_->world->registry().get<scene::Transform>(bodies_->player).position);
}

} // namespace dwe::game::field
