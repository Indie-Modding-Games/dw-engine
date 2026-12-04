#include "field/actors/PartnerFollowLook.hpp"

#include <dwe/assets/model_data.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/field/partner_follow.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/game/partner/field_animation.hpp>
#include <dwe/game/partner/state.hpp>
#include <dwe/scene/components.hpp>

#include <cstdint>
#include <optional>

#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

namespace {

// anim.c: startAnimation switches clips at once, for the player, the partner and the NPCs alike;
// the partner ends a clip's pass before its walk changes (partner.c: partnerTickWalking, in
// game::field::PartnerFollow), which is what keeps it from popping.
constexpr float ClipFadeSeconds = 0.0F;

} // namespace

void PartnerFollowLook::setPartnerMood(const game::partner::Conditions& conditions,
                                       std::int32_t happiness) {
  state_.partnerConditions = conditions;
  state_.partnerHappiness = happiness;
  core_.field->setPartnerMood(partnerMood());
}

bool PartnerFollowLook::animateFollowingPartner(FieldActor& actor, double seconds, bool followed) {
  // The field's follow picks the clip and moves the partner by its root motion, frame by frame
  // (game::field::PartnerFollow); the drawing plays that clip from its start each time it starts.
  const std::optional<game::field::PartnerClip> clip = core_.field->partnerFollowClip();
  if (!clip) {
    return false;
  }
  const auto id = static_cast<std::uint32_t>(clip->id);
  state_.partnerFollowDrawn = true;
  if (!followed && actor.motionClip == id) {
    // The follow takes over the clip the partner already plays (a care walk let go walking,
    // partner.c: tickPartnerToilet sub state 4): it goes on, not from its start.
    state_.partnerFollowStarts = clip->starts;
  }
  if (actor.motionClip != id || state_.partnerFollowStarts != clip->starts) {
    core::logDebug("[port:anim] startAnimation (anim.c:201): partner clip {} after {:.2f} s of "
                   "the last clip",
                   id, actor.player->time());
    actor.motion = core_.world.registry().get<scene::AnimationIntent>(actor.entity).motion;
    actor.motionClip = id;
    state_.partnerFollowStarts = clip->starts;
    actor.player->play(id, ClipFadeSeconds);
    // Back on a picked motion later (a care walk), the look starts over.
    state_.partnerLook = {};
  }
  actor.player->setSpeed(1.0F);
  static_cast<void>(actor.player->advance(static_cast<float>(seconds)));
  return true;
}

game::field::PartnerMood PartnerFollowLook::partnerMood() const {
  // partner.c: setPartnerIdle, setPartnerSlowWalking, partnerTickWalking (condition 0x10) and
  // updateConditionAnimation, by the original's animation ids the partner's model gives.
  const game::field::PartnerRules& rules = core_.field->rules().partner;
  const game::partner::FieldAnimation gesture = game::partner::conditionAnimation(
      state_.partnerConditions, state_.partnerHappiness,
      {.happyFrom = rules.happyGestureFrom, .unhappyBelow = rules.unhappyGestureBelow});
  std::optional<std::int32_t> gestureClip;
  if (!game::partner::isIdle(gesture) && cast_.partnerActor) {
    if (const auto id = cast_.partnerActor->character.clipOf(game::partner::nameOf(gesture))) {
      gestureClip = static_cast<std::int32_t>(*id);
    }
  }
  return {.tired = game::partner::idleAnimation(state_.partnerConditions) ==
                   game::partner::FieldAnimation::IdleTired,
          .unhappy = state_.partnerConditions.has(game::partner::Condition::Sulking),
          .gesture = gestureClip};
}

game::partner::FieldAnimation
PartnerFollowLook::partnerAnimation(const FieldActor& actor, scene::Motion motion, double seconds) {
  using game::partner::FieldAnimation;
  PartnerLook& look = state_.partnerLook;
  const game::field::PartnerRules& rules = core_.field->rules().partner;
  const auto standAgain = [&] {
    // partner.c:907: setPartnerIdle, and a new wait of 1 to gesture_idle_plays idle plays.
    look.base = game::partner::idleAnimation(state_.partnerConditions);
    look.gesture.reset();
    look.standingSeconds = 0.0;
    look.idlePlays = state_.gestureRandom.below(rules.gestureIdlePlays) + 1;
  };
  const bool changed = look.motion != motion;
  look.motion = motion;
  if (motion != scene::Motion::Idle) {
    // The walk is picked as it starts (setPartnerSlowWalking).
    if (changed) {
      look.base = motion == scene::Motion::Run
                      ? FieldAnimation::Run
                      : game::partner::walkAnimation(state_.partnerConditions);
      look.gesture.reset();
    }
    return look.base;
  }
  if (changed) {
    standAgain();
    return look.base;
  }
  if (look.gesture) {
    // partner.c:922: a gesture that ends stands again; one that repeats goes on until it walks.
    if (actor.motionClip == actor.character.clipOf(game::partner::nameOf(*look.gesture)) &&
        actor.player->finished()) {
      standAgain();
    }
    return look.gesture.value_or(look.base);
  }
  look.standingSeconds += seconds;
  const assets::AnimationClip* idle = actor.player->clip();
  const double idleSeconds =
      idle == nullptr ? 0.0
      : idle->ticksPerSecond > 0
          ? static_cast<double>(idle->frameCount) / static_cast<double>(idle->ticksPerSecond)
          : static_cast<double>(idle->duration);
  // partner.c:916: STOP_DISTANCE_TIMER > frameCount * EMOTION_ANIM_TIMEOUT.
  if (look.standingSeconds > idleSeconds * look.idlePlays) {
    const FieldAnimation chosen = game::partner::conditionAnimation(
        state_.partnerConditions, state_.partnerHappiness,
        {.happyFrom = rules.happyGestureFrom, .unhappyBelow = rules.unhappyGestureBelow});
    // A neutral mood keeps the idle it has; a model without the gesture's clip stands on.
    if (!game::partner::isIdle(chosen) &&
        actor.character.clipOf(game::partner::nameOf(chosen)).has_value()) {
      core::logDebug("[port:partner] updateConditionAnimation (partner.c:1012): {} after {:.2f} s "
                     "standing",
                     game::partner::nameOf(chosen), look.standingSeconds);
      look.gesture = chosen;
    }
  }
  return look.gesture.value_or(look.base);
}

} // namespace dwe::app
