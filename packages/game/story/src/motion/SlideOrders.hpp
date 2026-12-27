#pragma once

#include <cstdint>
#include <string_view>

#include "motion/MotionSlots.hpp"

namespace dwe::game::story::motion {

// The orders that slide a character without animation (script_interp.c: scriptInstruction46to58,
// tamer.c: tickEntityMoveTo and tickEntityMoveToAxis).
class SlideOrders {
public:
  // The slots and the port must outlive the orders.
  SlideOrders(MotionSlots& slots, ScriptCharactersPort& characters)
      : slots_{&slots}, characters_{&characters} {}

  // entity_move_to: slides to (x, z) in `frames` frames, without animation.
  void moveTo(std::int64_t character, std::int64_t x, std::int64_t z, std::int64_t frames);
  // entity_move_to_entity: slides to where `target` stands when the move starts.
  void moveToCharacter(std::int64_t character, std::int64_t target, std::int64_t frames);
  // entity_move_to_with_camera and entity_move_to_entity_with_camera: the camera follows.
  void moveToWithCamera(std::int64_t character, std::int64_t x, std::int64_t z,
                        std::int64_t frames);
  void moveToCharacterWithCamera(std::int64_t character, std::int64_t target, std::int64_t frames);
  // entity_move_to_axis: slides along one axis (0 x, 1 y, 2 z) to `position` in `frames` frames.
  void moveToAxis(std::int64_t character, std::int64_t position, std::int64_t axis,
                  std::int64_t frames);
  // entity_move_to_axis_with_camera: the camera follows.
  void moveToAxisWithCamera(std::int64_t character, std::int64_t position, std::int64_t axis,
                            std::int64_t frames);

  // Two of the engine's own: the character drops `depth` world units, or comes from `height` above
  // down to where it stands, `pull` units a second faster each second.
  void fall(std::int64_t character, float depth, float pull);
  void fallFrom(std::int64_t character, float height, float pull);

private:
  void slide(std::string_view order, std::int64_t character, MoveTo move);
  void slideAlong(std::string_view order, std::int64_t character, std::int64_t position,
                  std::int64_t axis, std::int64_t frames, bool withCamera);

  MotionSlots* slots_;
  ScriptCharactersPort* characters_;
};

} // namespace dwe::game::story::motion
