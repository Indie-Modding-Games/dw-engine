#include <Field.hpp>
#include <TalkReach.hpp>

#include <cstddef>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

using scene::Motion;

TalkReach::Interaction TalkReach::interaction() const {
  const CharacterState player = field_->actors().host().state();
  const glm::vec2 facing = ground(assets::forwardOfYaw(player.yaw));
  const GroundSquare square{.centre = ground(player.position),
                            .half = field_->rules().player.radius};
  const FieldNpcs& npcs = field_->npcs();
  if (npcs.talk().canTalkTo(square, facing) ||
      (generous_ && npcs.talk().canTalkTo(square, facing, true))) {
    return Interaction::Talk;
  }
  if (field_->stage().figures().faced(player.position, player.yaw) != nullptr) {
    return Interaction::Talk;
  }
  return confirmCell() != 0 ? Interaction::Cell : Interaction::None;
}

bool TalkReach::touchNpcs() {
  const CharacterState player = field_->actors().host().state();
  const FieldRules& rules = field_->rules();
  const glm::vec2 facing = ground(assets::forwardOfYaw(player.yaw));
  // map.c: entityCheckCollision tests the player one frame of its animation's motion ahead, so
  // pushing against an NPC touches it.
  float speed = 0.0F;
  if (player.motion == Motion::Run) {
    speed = rules.player.runSpeed;
  } else if (player.motion == Motion::Walk) {
    speed = rules.player.walkSpeed;
  }
  const glm::vec2 ahead =
      ground(player.position) + (facing * (speed * rules.transition.frameSeconds));
  FieldNpcs& npcs = field_->npcs();
  const std::size_t before = npcs.talk().contacts().size();
  const GroundSquare square{.centre = ahead, .half = rules.player.radius};
  const bool confirm = field_->actors().host().input().confirm;
  npcs.talk().touchFromPlayer(square, facing, player.motion == Motion::Idle, confirm);
  // The generous talk range only reaches what the original's would not: a confirm cell under or
  // ahead of the player goes before an NPC only the wider range finds (koda02's big NPC stands
  // next to the cells that run its talk, and its own section is empty).
  if (npcs.talk().contacts().size() == before && generous_ && confirm && confirmCell() == 0) {
    npcs.talk().touchFromPlayer(square, facing, player.motion == Motion::Idle, confirm, true);
  }
  return npcs.talk().contacts().size() > before;
}

std::int32_t TalkReach::confirmCell() const {
  const CharacterState player = field_->actors().host().state();
  const TriggerBands& bands = field_->rules().triggers;
  const assets::MapCollision& collision = field_->terrain().collision();
  std::int32_t value = collision.trigger(assets::originalCellAt(player.position)).value_or(0);
  if (generous_ && warpViaOf(value, bands) != WarpVia::Confirm) {
    // The generous talk range: the sign's cell in front of the player.
    const glm::vec3 ahead =
        player.position + (assets::forwardOfYaw(player.yaw) * GenerousSignAhead);
    value = collision.trigger(assets::originalCellAt(ahead)).value_or(0);
  }
  return warpViaOf(value, bands) == WarpVia::Confirm ? value : 0;
}

} // namespace dwe::game::field
