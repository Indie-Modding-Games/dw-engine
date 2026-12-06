#include "motion/SceneOrders.hpp"

#include "motion/MotionPoints.hpp"

namespace dwe::game::story::motion {

namespace {

// The low byte of `value` read as a signed byte, as the scripts keep some operands.
std::int64_t signedByte(std::int64_t value) {
  constexpr std::int64_t ByteMask = 0xFF;
  constexpr std::int64_t SignBit = 0x80;
  constexpr std::int64_t ByteRange = 0x100;
  const std::int64_t low = value & ByteMask;
  return low >= SignBit ? low - ByteRange : low;
}

} // namespace

void SceneOrders::moveMapSprite(std::int64_t slot, std::int64_t object, std::int64_t steps,
                                std::int64_t x, std::int64_t y) {
  // The steps are a signed byte (overworld.c: tickMoveObjectTo).
  const std::int64_t signedSteps = signedByte(steps);
  slots_->fill(FirstSpriteSlot + slot, object,
               SpriteMove{.target = {static_cast<std::int32_t>(x), static_cast<std::int32_t>(y)},
                          .steps = signedSteps,
                          .perFrame = std::nullopt});
}

void SceneOrders::turnMapObject(std::int64_t object, std::int64_t direction) {
  // script_interp.c: SCRIPT_OP_ROTATE_3D_OBJECT keeps the direction as a signed byte.
  const std::int64_t signedDirection = signedByte(direction);
  slots_->fill(FirstObjectSlot, object, MapObjectTurn{.direction = signedDirection});
}

void SceneOrders::cameraTo(std::int64_t frames, std::int64_t x, std::int64_t z) {
  // map.c: tickCameraMoveTo aims at the player's height.
  const float y = characters_->position(PlayerScriptId).y;
  slots_->fill(CameraSlot, PlayerScriptId,
               CameraPan{.target = std::nullopt, .point = groundPoint(x, z, y), .frames = frames});
}

void SceneOrders::cameraToCharacter(std::int64_t character, std::int64_t frames) {
  slots_->fill(CameraSlot, character,
               CameraPan{.target = character, .point = {}, .frames = frames});
}

} // namespace dwe::game::story::motion
