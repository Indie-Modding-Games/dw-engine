#include "motion/MoveTicker.hpp"

#include <CoreLog.hpp>
#include <MapDocument.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <type_traits>
#include <variant>

#include "motion/MotionPoints.hpp"
#include "motion_messages.hpp"

namespace dwe::game::story::motion {

namespace messages = motion_messages;

namespace {

constexpr float Turn = 2.0F * std::numbers::pi_v<float>;

// A division as the original's processor gives it: by zero it gives -1, or 1 for a negative
// dividend, as its div does without a check (overworld.c: tickMoveObjectTo has none).
std::int32_t divideLikeOriginal(std::int32_t dividend, std::int32_t divisor) {
  if (divisor == 0) {
    return dividend >= 0 ? -1 : 1;
  }
  return dividend / divisor;
}

// One coordinate of tickMoveObjectTo's step: it stops at the target once past it, and a zero step
// lands on it.
std::int32_t spriteStep(std::int32_t value, std::int32_t target, std::int32_t step) {
  const std::int32_t next = value + step;
  if (step > 0) {
    return next >= target ? target : next;
  }
  if (step < 0) {
    return next <= target ? target : next;
  }
  return target;
}

// Whether a coordinate moving by `step` reached `target`, as tickEntityMoveTo tests it: a step
// down ends at or below the target, a step up at or above (tamer.c:1150-1170), a zero step at once.
bool reached(float value, float target, float step) {
  if (step == 0.0F) {
    return true;
  }
  return step < 0.0F ? value <= target : value >= target;
}

constexpr std::int64_t PartnerWalkFrames = 600;

// The yaw `turn` closer to `wanted`, the short way (overworld.c: getRotationDifference,
// rotateEntity); nothing once it gets there.
std::optional<float> turnToward(float yaw, float wanted, float turn) {
  const float difference = std::remainder(wanted - yaw, Turn);
  if (std::abs(difference) <= turn) {
    return std::nullopt;
  }
  return yaw + (difference < 0.0F ? -turn : turn);
}

// Whether a walk's step from `position` passes `point` without ending in the point's cell
// (tickEntityWalkTo ends a walk on the cell, and the point is always in its own cell).
bool landsOnPoint(glm::vec3 position, glm::vec3 point, glm::vec3 step) {
  glm::vec3 toPoint = point - position;
  toPoint.y = 0.0F;
  const glm::vec3 next = position + step;
  return glm::length(toPoint) <= glm::length(step) &&
         assets::originalCellAt(next) != assets::originalCellAt(point);
}

} // namespace

bool MoveTicker::tick(MotionSlot& slot) {
  if (const auto* turn = std::get_if<MapObjectTurn>(&slot.move)) {
    return scene_->turnMapObject(slot.character, turn->direction);
  }
  if (auto* sprite = std::get_if<SpriteMove>(&slot.move)) {
    return tick(slot.character, *sprite);
  }
  if (!std::holds_alternative<CameraPan>(slot.move) && !characters_->slotOf(slot.character)) {
    return true;
  }
  followWithCamera(slot);
  return std::visit(
      [&](auto& move) {
        using Kind = std::decay_t<decltype(move)>;
        if constexpr (std::is_same_v<Kind, SetRotation>) {
          // tamer.c: tickEntitySetRotation.
          characters_->turn(slot.character, move.yaw);
          return true;
        } else if constexpr (std::is_same_v<Kind, CameraPan>) {
          return tick(move);
        } else if constexpr (std::is_same_v<Kind, MapObjectTurn> ||
                             std::is_same_v<Kind, SpriteMove>) {
          return true;
        } else {
          return tick(slot.character, move);
        }
      },
      slot.move);
}

void MoveTicker::followWithCamera(MotionSlot& slot) {
  const bool withCamera = std::visit(
      [](const auto& move) {
        if constexpr (requires { move.withCamera; }) {
          return move.withCamera;
        } else {
          return false;
        }
      },
      slot.move);
  if (!withCamera) {
    return;
  }
  const glm::vec3 position = characters_->position(slot.character);
  if (slot.cameraFrom) {
    scene_->shiftCamera(position - *slot.cameraFrom);
  }
  slot.cameraFrom = position;
}

bool MoveTicker::tick(std::int64_t character, LookAt& move) {
  // tamer.c: tickLookAtEntity takes the target's place on the first frame and turns from the next.
  if (!move.point) {
    if (!characters_->slotOf(move.target)) {
      core::logWarning("{}", messages::formatMessage(messages::TargetGone, character, move.target));
      return true;
    }
    move.point = characters_->position(move.target);
    return false;
  }
  const glm::vec3 position = characters_->position(character);
  const float wanted = assets::yawOfDirection(*move.point - position);
  const std::optional<float> next =
      turnToward(characters_->yaw(character), wanted, rules_.lookTurnPerFrame);
  characters_->turn(character, next.value_or(wanted));
  return !next.has_value();
}

bool MoveTicker::tick(std::int64_t character, Walk& move) {
  // tamer.c: tickEntityWalkTo faces the target every frame and ends on its cell; walking to a
  // character also ends on touching one. The walk animation moves the character meanwhile.
  const std::optional<glm::vec3> point = faceWalkTarget(character, move);
  if (!point) {
    core::logWarning("{}", messages::formatMessage(messages::TargetGone, character, *move.target));
    characters_->drive(character, {}, Glide::Walk);
    return true;
  }
  const glm::vec3 position = characters_->position(character);
  const float speed = walkSpeed(character, move);
  const float yaw = characters_->yaw(character);
  // getModelTile's cells, as tickEntityWalkTo compares them: a point on a cell edge is in the cell
  // away from 0, where the walk overshoots to.
  const bool onCell = assets::originalCellAt(position) == assets::originalCellAt(*point);
  const bool touching = move.target && move.stepped && characters_->wouldTouchCharacter(character);
  if (onCell || touching) {
    characters_->drive(character, {}, Glide::Walk);
    return true;
  }
  if (character == PartnerScriptId && ++move.frames > PartnerWalkFrames) {
    core::logWarning("{}",
                     messages::formatMessage(messages::PartnerWalkTimedOut, PartnerWalkFrames));
    if (!move.target) {
      characters_->place(character, glm::vec3{point->x, position.y, point->z});
    }
    characters_->drive(character, {}, Glide::Walk);
    return true;
  }
  const glm::vec3 velocity = assets::forwardOfYaw(yaw) * speed;
  if (!move.target && landsOnPoint(position, *point, velocity * rules_.frameSeconds)) {
    // The point is on its cell's corner and this step would cross it without entering the cell:
    // walking at the point from any side but the cell's own, the walker would go back and forth
    // across the corner for ever. The original's whole-unit steps (the clip's step, rotated and
    // shifted down) wander off the line a little on every pass until one lands in the cell, a few
    // passes later (mgen13's way into the back dimension: the boss walks back to its spot after
    // the fight, script 63 section 0x3c). The walker takes that pass at once: it stops on the
    // point, which is in the cell.
    characters_->place(character, glm::vec3{point->x, position.y, point->z});
    characters_->drive(character, {}, Glide::Walk);
    return true;
  }
  characters_->drive(character, velocity, Glide::Walk);
  move.stepped = true;
  return false;
}

bool MoveTicker::tick(std::int64_t character, MoveTo& move) {
  // tamer.c: tickEntityMoveTo. With no slide in progress it takes the step on this frame and moves
  // from the next; a slide ordered while another runs goes on with that one's step (the original
  // keeps one step for every slot). The slide is done on the frame both axes are at or past the
  // point, and the character stays where that step left it: the original sets each axis on the
  // point once past it, but the animation's own position, which the step moved too, overwrites it
  // on the next animation tick (anim.c: applyRootMomentum), so an axis already past keeps stepping
  // and the slide ends up to one step beyond the point.
  const glm::vec3 position = characters_->position(character);
  if (move.target && !move.aimed) {
    // tamer.c: tickEntityMoveTo aims at where the target stands on the first frame.
    if (!characters_->slotOf(*move.target)) {
      core::logWarning("{}",
                       messages::formatMessage(messages::TargetGone, character, *move.target));
      return true;
    }
    move.point = characters_->position(*move.target);
    move.point.y = position.y;
    move.aimed = true;
  }
  if (!slideStep_) {
    slideStep_ = SlideStep{.x = stepOf(move.point.x, position.x, move.frames),
                           .z = stepOf(move.point.z, position.z, move.frames)};
    characters_->drive(character,
                       glm::vec3{slideStep_->x, 0.0F, slideStep_->z} / rules_.frameSeconds,
                       Glide::Move);
    return false;
  }
  const glm::vec3 step{slideStep_->x, 0.0F, slideStep_->z};
  if (reached(position.x, move.point.x, step.x) && reached(position.z, move.point.z, step.z)) {
    characters_->drive(character, {}, Glide::Move);
    slideStep_.reset();
    return true;
  }
  characters_->drive(character, step / rules_.frameSeconds, Glide::Move);
  return false;
}

bool MoveTicker::tick(std::int64_t character, MoveToAxis& move) {
  // tamer.c: tickEntityMoveToAxis, the same along one axis with the same step (its x).
  const glm::vec3 axis = worldAxis(move.axis);
  const glm::vec3 position = characters_->position(character);
  const float value = glm::dot(position, axis);
  if (!slideStep_) {
    slideStep_ = SlideStep{.x = stepOf(move.position, value, move.frames), .z = 0.0F};
    characters_->drive(character, axis * (slideStep_->x / rules_.frameSeconds), Glide::Move);
    return false;
  }
  if (!reached(value, move.position, slideStep_->x)) {
    characters_->drive(character, axis * (slideStep_->x / rules_.frameSeconds), Glide::Move);
    return false;
  }
  // It stays where its last step left it, up to one step past the position, as tickEntityMoveTo.
  characters_->drive(character, {}, Glide::Walk);
  slideStep_.reset();
  return true;
}

bool MoveTicker::tick(std::int64_t character, Fall& move) {
  const float left = characters_->position(character).y - move.floor;
  if (left <= 0.0F) {
    characters_->drive(character, {}, Glide::Walk);
    return true;
  }
  move.speed += move.pull * rules_.frameSeconds;
  const float down = std::min(move.speed, left / rules_.frameSeconds);
  characters_->drive(character, {0.0F, -down, 0.0F}, Glide::Walk);
  return false;
}

bool MoveTicker::tick(CameraPan& move) {
  // map.c: checkCameraMovement starts the pan on the first frame and reports it done on the frame
  // after it gets there; the camera's target is taken when it starts (tickCameraMoveToEntity).
  if (move.started) {
    return !scene_->cameraPanning();
  }
  glm::vec3 point = move.point;
  if (move.target) {
    if (!characters_->slotOf(*move.target)) {
      core::logWarning("{}",
                       messages::formatMessage(messages::TargetGone, CameraSlot, *move.target));
      return true;
    }
    point = characters_->position(*move.target);
  }
  scene_->panCamera(point, frames(move.frames) * rules_.frameSeconds);
  move.started = true;
  return false;
}

bool MoveTicker::tick(std::int64_t object, SpriteMove& move) {
  // overworld.c: tickMoveObjectTo takes the step and moves on the same frame, and ends once both
  // coordinates are on the target.
  const std::optional<glm::ivec2> position = scene_->mapSpritePosition(object);
  if (!position) {
    core::logWarning("{}", messages::formatMessage(messages::NoMapSprite, object));
    return true;
  }
  if (!move.perFrame) {
    const auto steps = static_cast<std::int32_t>(move.steps);
    move.perFrame = glm::ivec2{divideLikeOriginal(move.target.x - position->x, steps),
                               divideLikeOriginal(move.target.y - position->y, steps)};
  }
  const glm::ivec2 next{spriteStep(position->x, move.target.x, move.perFrame->x),
                        spriteStep(position->y, move.target.y, move.perFrame->y)};
  scene_->placeMapSprite(object, next);
  return next == move.target;
}

float MoveTicker::stepOf(float target, float value, std::int64_t count) {
  // tamer.c: tickEntityMoveTo and tickEntityMoveToAxis divide on the original's whole units,
  // toward zero: a slide shorter than its frame count takes no step on that axis.
  const auto divisor = static_cast<std::int32_t>(frames(count));
  const auto distance = static_cast<std::int32_t>(std::lround(target - std::round(value)));
  return static_cast<float>(distance / divisor);
}

float MoveTicker::frames(std::int64_t count) {
  if (count > 0) {
    return static_cast<float>(count);
  }
  core::logWarning("{}", messages::formatMessage(messages::NoFrames, "move", count));
  return 1.0F;
}

float MoveTicker::walkSpeed(std::int64_t character, const Walk& move) const {
  // Every form of the original walks on its clip. A form whose model has no walk or run plays a
  // stand-in that carries nobody, and would never get there: it goes at its field speed instead.
  const float speed = characters_->groundSpeed(character, move.clip);
  return speed > 0.0F ? speed : characters_->fieldSpeed(character, move.running);
}

std::optional<glm::vec3> MoveTicker::faceWalkTarget(std::int64_t character, const Walk& move) {
  glm::vec3 point = move.point;
  if (move.target) {
    if (!characters_->slotOf(*move.target)) {
      return std::nullopt;
    }
    point = characters_->position(*move.target);
  }
  glm::vec3 toward = point - characters_->position(character);
  toward.y = 0.0F;
  if (glm::length(toward) > 0.0F) {
    characters_->turn(character, assets::yawOfDirection(toward));
  }
  return point;
}

} // namespace dwe::game::story::motion
