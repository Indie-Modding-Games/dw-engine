#include "motion/WalkOrders.hpp"

#include <CoreLog.hpp>

#include "motion/MotionPoints.hpp"
#include "motion_messages.hpp"

namespace dwe::game::story::motion {

namespace messages = motion_messages;

namespace {

// The walk clip of a walk animation: the player's walks start at clip 2, the others' at clip 2 in
// steps of 2 (script_interp.c: scriptSetEntityWalking).
std::int64_t walkClip(std::int64_t character, std::int64_t animation) {
  return character == PlayerScriptId ? animation + 2 : (animation + 1) * 2;
}

} // namespace

void WalkOrders::walk(std::string_view order, std::int64_t character,
                      std::optional<std::int64_t> target, glm::vec3 point, std::int64_t animation,
                      bool withCamera) {
  const auto slot = slots_->slotFor(order, character);
  if (!slot) {
    return;
  }
  const std::int64_t clip = walkClip(character, animation);
  characters_->animate(character, clip);
  const Walk walk{.target = target,
                  .point = point,
                  .clip = clip,
                  .running = animation != 0,
                  .withCamera = withCamera};
  core::logDebug("{}", messages::formatMessage(messages::WalkClip, character, animation, clip,
                                               ticker_->walkSpeed(character, walk)));
  // tickEntityWalkTo faces the target before the walk clip's first step moves the walker, so that
  // step already goes toward it, never along the facing the walker had.
  static_cast<void>(ticker_->faceWalkTarget(character, walk));
  slots_->fill(*slot, character, walk);
}

void WalkOrders::walkTo(std::int64_t character, std::int64_t x, std::int64_t z,
                        std::int64_t animation) {
  walk("entity_walk_to", character, std::nullopt,
       groundPoint(x, z, characters_->position(character).y), animation, false);
}

void WalkOrders::walkToCharacter(std::int64_t character, std::int64_t animation,
                                 std::int64_t target) {
  walk("entity_walk_to_entity", character, target, {}, animation, false);
}

void WalkOrders::walkToWithCamera(std::int64_t character, std::int64_t x, std::int64_t z,
                                  std::int64_t animation) {
  walk("entity_walk_to_with_camera", character, std::nullopt,
       groundPoint(x, z, characters_->position(character).y), animation, true);
}

void WalkOrders::walkToCharacterWithCamera(std::int64_t character, std::int64_t animation,
                                           std::int64_t target) {
  walk("entity_walk_to_entity_with_camera", character, target, {}, animation, true);
}

} // namespace dwe::game::story::motion
