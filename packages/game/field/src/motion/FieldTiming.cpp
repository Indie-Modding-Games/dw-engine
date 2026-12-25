#include <Field.hpp>
#include <FieldTiming.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

using scene::Transform;

void beginTransforms(Field& field) {
  entt::registry& registry = field.bodies().world->registry();
  scene::beginTick(registry.get<Transform>(field.bodies().player));
  scene::beginTick(registry.get<Transform>(field.bodies().partner));
  for (const GuestPlayer& player : field.actors().guests().players()) {
    scene::beginTick(registry.get<Transform>(player.entity));
    if (player.partner) {
      scene::beginTick(registry.get<Transform>(player.partner->entity));
    }
  }
  field.npcs().walk().beginTick();
  field.stage().figures().beginTick();
}

std::optional<scene::Pose> glidePose(const FrameGlide& glide, const Transform& transform,
                                     float alpha, float tickSeconds, float frame) {
  if (!glide.on || transform.position != glide.to.position || transform.yaw != glide.to.yaw) {
    return std::nullopt;
  }
  const float done = std::clamp((glide.seconds + (alpha * tickSeconds)) / frame, 0.0F, 1.0F);
  const float turn = std::remainder(glide.to.yaw - glide.from.yaw, Turn);
  return scene::Pose{.position = glm::mix(glide.from.position, glide.to.position, done),
                     .yaw = glide.from.yaw + (turn * done)};
}

} // namespace

void FieldTiming::settle() {
  if (!std::exchange(ran_, false)) {
    stopGlides();
  }
  beginTransforms(*field_);
}

void FieldTiming::beginTick(float seconds) {
  ran_ = true;
  gameTimeRan_ = false;
  beginTransforms(*field_);
  player_.seconds += tickSeconds_;
  partner_.seconds += tickSeconds_;
  tickSeconds_ = seconds;
}

void FieldTiming::stopGlides() {
  player_.on = false;
  partner_.on = false;
}

void FieldTiming::startGlide(scene::Entity entity) {
  FrameGlide& glide = entity == bodies_->player ? player_ : partner_;
  const auto& transform = bodies_->world->registry().get<Transform>(entity);
  const float frame = bodies_->rules.transition.frameSeconds;
  // From where it is drawn now, at the start of this tick: on a frame that starts early (a press
  // from standing) the last glide had not ended.
  const std::optional<scene::Pose> drawn =
      ran_ ? glidePose(glide, transform, 0.0F, tickSeconds_, frame) : std::nullopt;
  glide.from = drawn.value_or(scene::Pose{.position = transform.position, .yaw = transform.yaw});
  glide.seconds = 0.0F;
  glide.on = true;
}

void FieldTiming::endGlide(scene::Entity entity) {
  FrameGlide& glide = entity == bodies_->player ? player_ : partner_;
  const auto& transform = bodies_->world->registry().get<Transform>(entity);
  glide.to = {.position = transform.position, .yaw = transform.yaw};
}

scene::Pose FieldTiming::drawnPose(scene::Entity entity, float alpha) const {
  const auto& transform = bodies_->world->registry().get<Transform>(entity);
  if (!smooth_) {
    return {.position = transform.position, .yaw = transform.yaw};
  }
  std::optional<scene::Pose> pose;
  const float frame = bodies_->rules.transition.frameSeconds;
  if (ran_ && entity == bodies_->player) {
    pose = glidePose(player_, transform, alpha, tickSeconds_, frame);
  } else if (ran_ && entity == bodies_->partner) {
    pose = glidePose(partner_, transform, alpha, tickSeconds_, frame);
  }
  return pose.value_or(scene::interpolate(transform, alpha));
}

} // namespace dwe::game::field
