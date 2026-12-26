#include <CoreLog.hpp>
#include <Field.hpp>
#include <HostPlayer.hpp>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Transform;

WalkStep hostStep(const Field& field, const FieldInput& input, MoveTarget& target) {
  const float deadZone = field.rules().input.deadZone;
  if (glm::length(input.stick) > deadZone) {
    target.clear();
    return stickStep(field.stage().camera(), input, deadZone);
  }
  if (!target.active()) {
    return {};
  }
  return {.direction = glm::vec2{0.0F},
          .run = input.run,
          .sprint = input.run && input.sprint,
          .followPath = true};
}

} // namespace

HostPlayer::HostPlayer(Field& field, const FieldBodies& bodies) : field_(&field), bodies_(&bodies) {
  entt::registry& registry = bodies.world->registry();
  registry.emplace<Transform>(bodies.player);
  registry.emplace<scene::ModelRef>(bodies.player, bodies.rules.player.model);
  registry.emplace<AnimationIntent>(bodies.player);
  registry.emplace<scene::PlayerTag>(bodies.player, HostPlayerId);
}

void HostPlayer::setInput(const FieldInput& input) {
  input_ = input;
  if (input.cancelTarget) {
    dropMoveTarget();
  }
  const FieldHolds& holds = field_->stage().holds();
  // A click while something holds the player is not a walk order: it would walk him once let go.
  if (input.moveTarget && !field_->transition().mapChangePending() && !holds.heldByScript() &&
      !holds.heldForCare() && holds.heldForItem() == ItemHold::None &&
      !field_->stage().ride().riding()) {
    walk_.target().plan(*field_, state().position, *input.moveTarget);
  }
}

CharacterState HostPlayer::state() const {
  return characterStateOf(bodies_->world->registry(), bodies_->player);
}

void HostPlayer::dropMoveTarget() {
  if (!walk_.target().empty()) {
    core::logDebug("[field] the click-to-move target is dropped");
  }
  walk_.target().clear();
}

std::int32_t HostPlayer::takeFrames(float seconds) {
  const FieldRules& rules = bodies_->rules;
  return walk_.takeFrames(seconds, rules.transition.frameSeconds,
                          walk_.wants(input_, rules.input.deadZone));
}

void HostPlayer::move(std::int32_t frames) {
  entt::registry& registry = bodies_->world->registry();
  if (frames > 0) {
    FieldTiming& timing = field_->actors().timing();
    auto& transform = registry.get<Transform>(bodies_->player);
    // map.c: entityCheckCollision as collisionGrace calls it: the grace counts the partner among
    // what blocks a side.
    const WalkTouch partner = [this](glm::vec3 from, glm::vec2 step) {
      const GroundSquare self{.centre = ground(from) + step, .half = bodies_->rules.player.radius};
      const GroundSquare there{.centre = ground(bodies_->partnerPosition()),
                               .half = bodies_->rules.partner.mover.radius};
      return squaresOverlap(self, there);
    };
    timing.startGlide(bodies_->player);
    for (std::int32_t frame = 0; frame < frames; ++frame) {
      walk_.step(*field_, transform, hostStep(*field_, input_, walk_.target()), partner);
    }
    timing.endGlide(bodies_->player);
  }
  // The original faces the way the pad points even against a wall (tamer.c: setTamerDirection),
  // and keeps its walk or run animation playing at full speed there: it is the animation that moves
  // it (anim.c: applyRootMomentum), and the collision only cancels the movement.
  registry.get<AnimationIntent>(bodies_->player) = {.motion = walk_.motion(), .speedScale = 1.0F};
}

void HostPlayer::turnTo(glm::vec3 point) {
  auto& player = bodies_->world->registry().get<Transform>(bodies_->player);
  const glm::vec3 toPoint = point - player.position;
  if (toPoint.x != 0.0F || toPoint.z != 0.0F) {
    // At once (entityLookAtLocation): nothing to draw between the old facing and the new.
    player.yaw = assets::yawOfDirection(toPoint);
    player.previousYaw = player.yaw;
  }
}

} // namespace dwe::game::field
