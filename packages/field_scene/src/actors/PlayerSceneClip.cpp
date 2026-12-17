#include "actors/PlayerSceneClip.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <FieldActor.hpp>
#include <FieldSceneMessages.hpp>

#include <cstdint>
#include <optional>

#include "actors/ClipFade.hpp"
#include "actors/FieldCast.hpp"

namespace dwe::app {

namespace {} // namespace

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
