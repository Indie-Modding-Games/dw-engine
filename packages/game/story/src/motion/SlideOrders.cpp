#include "motion/SlideOrders.hpp"

#include <CoreLog.hpp>

#include <string>

#include "motion/MotionPoints.hpp"
#include "motion_messages.hpp"

namespace dwe::game::story::motion {

namespace messages = motion_messages;

void SlideOrders::slide(std::string_view order, std::int64_t character, MoveTo move) {
  if (const auto slot = slots_->slotFor(order, character)) {
    slots_->fill(*slot, character, move);
  }
}

void SlideOrders::moveTo(std::int64_t character, std::int64_t x, std::int64_t z,
                         std::int64_t frames) {
  slide("entity_move_to", character,
        MoveTo{.target = std::nullopt,
               .point = groundPoint(x, z, characters_->position(character).y),
               .frames = frames,
               .withCamera = false,
               .aimed = false});
}

void SlideOrders::moveToCharacter(std::int64_t character, std::int64_t target,
                                  std::int64_t frames) {
  core::logDebug("{}", messages::formatMessage(messages::MoveToCharacter, "entity_move_to_entity"));
  slide(
      "entity_move_to_entity", character,
      MoveTo{.target = target, .point = {}, .frames = frames, .withCamera = false, .aimed = false});
}

void SlideOrders::moveToWithCamera(std::int64_t character, std::int64_t x, std::int64_t z,
                                   std::int64_t frames) {
  core::logDebug("{}", std::string{messages::MoveToWithCamera});
  slide("entity_move_to_with_camera", character,
        MoveTo{.target = std::nullopt,
               .point = groundPoint(x, z, characters_->position(character).y),
               .frames = frames,
               .withCamera = true,
               .aimed = false});
}

void SlideOrders::moveToCharacterWithCamera(std::int64_t character, std::int64_t target,
                                            std::int64_t frames) {
  core::logDebug("{}", messages::formatMessage(messages::MoveToCharacter,
                                               "entity_move_to_entity_with_camera"));
  slide(
      "entity_move_to_entity_with_camera", character,
      MoveTo{.target = target, .point = {}, .frames = frames, .withCamera = true, .aimed = false});
}

void SlideOrders::slideAlong(std::string_view order, std::int64_t character, std::int64_t position,
                             std::int64_t axis, std::int64_t frames, bool withCamera) {
  if (const auto slot = slots_->slotFor(order, character)) {
    // The original's y and z point the other way from the world's (core::fromOriginalAxes).
    const float sign = glm::dot(worldAxis(axis), core::fromOriginalAxes(worldAxis(axis)));
    slots_->fill(*slot, character,
                 MoveToAxis{.axis = axis,
                            .position = sign * static_cast<float>(position),
                            .frames = frames,
                            .withCamera = withCamera});
  }
}

void SlideOrders::moveToAxis(std::int64_t character, std::int64_t position, std::int64_t axis,
                             std::int64_t frames) {
  slideAlong("entity_move_to_axis", character, position, axis, frames, false);
}

void SlideOrders::moveToAxisWithCamera(std::int64_t character, std::int64_t position,
                                       std::int64_t axis, std::int64_t frames) {
  slideAlong("entity_move_to_axis_with_camera", character, position, axis, frames, true);
}

void SlideOrders::fall(std::int64_t character, float depth, float pull) {
  if (const auto slot = slots_->slotFor("fall", character)) {
    const float floor = characters_->position(character).y - depth;
    slots_->fill(*slot, character, Fall{.floor = floor, .pull = pull});
  }
}

void SlideOrders::fallFrom(std::int64_t character, float height, float pull) {
  if (const auto slot = slots_->slotFor("fall_from", character)) {
    const glm::vec3 ground = characters_->position(character);
    characters_->place(character, ground + glm::vec3{0.0F, height, 0.0F});
    slots_->fill(*slot, character, Fall{.floor = ground.y, .pull = pull});
  }
}

} // namespace dwe::game::story::motion
