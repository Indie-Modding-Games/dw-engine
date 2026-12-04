#include "field/actors/PlayerSceneClip.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/game/field/field.hpp>

#include <cstdint>
#include <optional>

#include "core/ui/Messages.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"

namespace dwe::app {

namespace {

// anim.c: startAnimation switches clips at once, for the player, the partner and the NPCs alike;
// the partner ends a clip's pass before its walk changes (partner.c: partnerTickWalking, in
// game::field::PartnerFollow), which is what keeps it from popping.
constexpr float ClipFadeSeconds = 0.0F;

} // namespace

void PlayerSceneClip::setPlayerClip(std::optional<std::uint32_t> clip) {
  playerSceneClip_ = false;
  FieldActor& actor = *cast_.playerActor;
  if (clip == actor.heldClip) {
    return;
  }
  actor.heldClip = clip;
  if (clip) {
    ++playerClipStarts_;
    if (!actor.player->play(*clip, ClipFadeSeconds)) {
      core::logWarning("{}", core::formatMessage(messages::NoPlayerClip, *clip));
    }
  } else {
    // The motion's clip starts again on the next frame.
    actor.motion.reset();
  }
}

void PlayerSceneClip::playPlayerSceneClip(std::optional<std::uint32_t> clip) {
  setPlayerClip(clip);
  playerSceneClip_ = clip.has_value();
}

bool PlayerSceneClip::playerClipPlaying() const {
  return cast_.playerActor->heldClip && !cast_.playerActor->player->finished();
}

std::optional<game::field::PlayedClip> PlayerSceneClip::playerHeldClip() const {
  if (!cast_.playerActor->heldClip) {
    return std::nullopt;
  }
  return game::field::PlayedClip{.clip = *cast_.playerActor->heldClip, .starts = playerClipStarts_};
}

bool PlayerSceneClip::playerClipPlayedThrough() const {
  return !cast_.playerActor->heldClip || cast_.playerActor->player->playedThrough();
}

} // namespace dwe::app
