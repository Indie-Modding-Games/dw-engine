#include "actors/PartnerSceneClip.hpp"

#include <AnimationPlayer.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <FieldActor.hpp>
#include <FieldSceneMessages.hpp>
#include <ModelData.hpp>

#include <cstdint>
#include <limits>
#include <optional>
#include <utility>

#include "actors/ClipFade.hpp"
#include "actors/FieldCast.hpp"
#include "actors/PartnerFollowLook.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

void PartnerSceneClip::playPartnerClip(std::optional<std::uint32_t> clipId, bool moves) {
  state_.partnerClipOnceAt.reset();
  state_.partnerClip = clipId;
  state_.partnerClipStarted = false;
  if (clipId) {
    ++state_.partnerClipStarts;
  }
  // A held fighter's tween starts over with the next battle clip, even the same one again.
  cast_.partnerActor->clipTween = {};
  // The clip's root motion carries the partner as a script's clip does (Field::moveByClip); a
  // scene's clip that does not move it stops the one before.
  const bool wasMoving = std::exchange(state_.partnerClipMoves, moves && clipId.has_value());
  if (state_.partnerClipMoves || wasMoving) {
    core_.field->stage().script().moveByClip(cast_.partnerActor->entity,
                                             state_.partnerClipMoves ? clipId : std::nullopt);
  }
  // Back from the scene it stands again with a new wait.
  partnerFollowLookState_.partnerLook = {};
  // The partner's motion picks its clip again from the next update.
  cast_.partnerActor->motion.reset();
}

bool PartnerSceneClip::partnerClipFinished() const {
  // A clip the model lacks counts as finished, so that no scene waits for it.
  return state_.partnerClip && state_.partnerClipStarted &&
         (!state_.partnerClipPlays || cast_.partnerActor->player->playedThrough());
}

double PartnerSceneClip::partnerClipFramesLeft() const {
  if (!state_.partnerClip || !state_.partnerClipStarted) {
    return std::numeric_limits<double>::infinity();
  }
  const animation::AnimationPlayer& player = *cast_.partnerActor->player;
  const assets::AnimationClip* clip = player.clip();
  if (!state_.partnerClipPlays || clip == nullptr) {
    return 0.0;
  }
  if (clip->ticksPerSecond == 0 || clip->tickCount == 0) {
    return player.playedThrough() ? 0.0 : 1.0;
  }
  // The keyframes have the counted loops unrolled, so the clip's ticks are all its frames.
  return static_cast<double>(clip->tickCount) -
         (player.time() * static_cast<double>(clip->ticksPerSecond));
}

void PartnerSceneClip::playPartnerClipOnce(std::uint32_t clipId) {
  playPartnerClip(clipId);
  state_.partnerClipOnceAt = core_.field->actors().partner().state().position;
}

std::optional<game::field::PlayedClip> PartnerSceneClip::partnerSceneClip() const {
  if (!state_.partnerClip) {
    return std::nullopt;
  }
  return game::field::PlayedClip{.clip = *state_.partnerClip, .starts = state_.partnerClipStarts};
}

void PartnerSceneClip::animatePartnerClip(double seconds) {
  FieldActor& actor = *cast_.partnerActor;
  if (!state_.partnerClipStarted && state_.partnerClip.has_value()) {
    state_.partnerClipStarted = true;
    const std::uint32_t clip = *state_.partnerClip;
    state_.partnerClipPlays = actor.player->play(clip);
    if (!state_.partnerClipPlays) {
      // A form the developer's evolve makes the partner (an enemy's, a character's) lacks some of
      // the partners' clips: it stands in its idle, and the clip counts as played through.
      core::logWarning("{}", core::formatMessage(messages::PartnerClipMissing, clip,
                                                 actor.character.model.str()));
      static_cast<void>(actor.player->play(0));
    }
    actor.player->setSpeed(1.0F);
  }
  static_cast<void>(actor.player->advance(static_cast<float>(seconds)));
  fadeActorClip(core_, actor, seconds);
}

void PartnerSceneClip::releasePartnerClipOnce() {
  if (!state_.partnerClipOnceAt) {
    return;
  }
  if (partnerClipFinished() ||
      core_.field->actors().partner().state().position != *state_.partnerClipOnceAt) {
    playPartnerClip(std::nullopt);
  }
}

} // namespace dwe::app
