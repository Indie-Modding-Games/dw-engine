#include "field/actors/ActorAnimation.hpp"

#include <dwe/animation/clip_sampling.hpp>
#include <dwe/assets/model_data.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/partner/field_animation.hpp>
#include <dwe/scene/components.hpp>
#include <dwe/scene/world.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/actors/PartnerFollowLook.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

namespace {

// anim.c: startAnimation switches clips at once, for the player, the partner and the NPCs alike;
// the partner ends a clip's pass before its walk changes (partner.c: partnerTickWalking, in
// game::field::PartnerFollow), which is what keeps it from popping.
constexpr float ClipFadeSeconds = 0.0F;
// anim.c: startAnimation switches clips at once.
constexpr float ScriptedClipFadeSeconds = 0.0F;

} // namespace

float ActorAnimation::clipGroundSpeed(scene::Entity entity, std::uint32_t clip) const {
  // A map's NPC walks for the script too (script_interp.c: scriptSetEntityWalking), as the wild
  // one of the forest's first fight leaves; without its speed the script would wait forever.
  const FieldActor* actor = cast_.actorOfEntity(entity);
  if (actor == nullptr) {
    return 0.0F;
  }
  const assets::AnimationClip* found = actor->model->findClip(clip);
  return found == nullptr ? 0.0F : animation::repeatGroundSpeed(*actor->model, *found);
}

float ActorAnimation::moverSpeed(scene::Entity entity, bool running) const {
  const FieldActor* actor = cast_.actorOfEntity(entity);
  if (actor == nullptr) {
    return 0.0F;
  }
  return running ? actor->runSpeed : actor->walkSpeed;
}

bool ActorAnimation::clipPlayedThrough(scene::Entity entity) const {
  const FieldActor* actor = cast_.actorOfEntity(entity);
  return actor == nullptr || actor->player == nullptr || actor->player->playedThrough();
}

void ActorAnimation::animate(FieldActor& actor, double seconds) {
  const bool partner = &actor == cast_.partnerActor.get();
  const bool followed = partner && std::exchange(partnerFollowLookState_.partnerFollowDrawn, false);
  if (animateFighter(actor)) {
    return;
  }
  if (actor.heldClip) {
    actor.player->setSpeed(1.0F);
    static_cast<void>(actor.player->advance(static_cast<float>(seconds)));
    return;
  }
  if (animateScripted(actor, seconds)) {
    return;
  }
  if (partner && partnerFollowLook_.animateFollowingPartner(actor, seconds, followed)) {
    return;
  }
  const auto& intent = core_.world.registry().get<scene::AnimationIntent>(actor.entity);
  const std::string_view animation =
      partner ? game::partner::nameOf(
                    partnerFollowLook_.partnerAnimation(actor, intent.motion, seconds))
              : scene::motionName(intent.motion);
  std::optional<std::uint32_t> clipId = actor.character.clipOf(animation);
  if (!clipId) {
    clipId = actor.character.clipOf(scene::motionName(intent.motion));
  }
  if (!clipId) {
    return;
  }
  if (actor.motion != intent.motion || actor.motionClip != clipId) {
    core::logDebug("[port:anim] startAnimation (anim.c:201): entity {} {} (clip {}) after {:.2f} s "
                   "of the last clip",
                   static_cast<std::uint32_t>(actor.entity), animation, *clipId,
                   actor.player->time());
    actor.motion = intent.motion;
    actor.motionClip = clipId;
    actor.player->play(*clipId, ClipFadeSeconds);
  }
  float speed = intent.speedScale;
  if (const assets::AnimationClip* clip = actor.player->clip();
      clip != nullptr && intent.motion != scene::Motion::Idle) {
    const float groundSpeed =
        intent.motion == scene::Motion::Run ? actor.runSpeed : actor.walkSpeed;
    const float clipSpeed = animation::repeatGroundSpeed(*actor.model, *clip);
    if (clipSpeed > 0.0F) {
      speed *= groundSpeed / clipSpeed;
    }
  }
  actor.player->setSpeed(speed);
  // The field moves the entity with its own speeds; the clip's root motion is left out.
  static_cast<void>(actor.player->advance(static_cast<float>(seconds)));
}

void ActorAnimation::restOnIdle(FieldActor& actor, double seconds) {
  // tamer.c:520 and overworld.c:1909 (setPartnerIdling): the menu opens with startAnimation(0) on
  // the player and the partner, whatever they played, the partner's condition clips too; their
  // ticks play it on while the menu stays open (FieldClock::MenuRest).
  if (actor.heldClip || actor.scriptedClip || actor.fighter) {
    animate(actor, 0.0);
    return;
  }
  const bool partner = &actor == cast_.partnerActor.get();
  const std::string_view idle = partner ? game::partner::nameOf(game::partner::FieldAnimation::Idle)
                                        : scene::motionName(scene::Motion::Idle);
  const std::optional<std::uint32_t> clipId = actor.character.clipOf(idle);
  if (!clipId) {
    return;
  }
  if (actor.motion != scene::Motion::Idle || actor.motionClip != clipId) {
    core::logDebug("[port:anim] setPartnerIdling (overworld.c:1909): entity {} rests on {} (clip "
                   "{}) behind the game menu",
                   static_cast<std::uint32_t>(actor.entity), idle, *clipId);
    actor.motion = scene::Motion::Idle;
    actor.motionClip = clipId;
    actor.player->play(*clipId, ClipFadeSeconds);
  }
  actor.player->setSpeed(1.0F);
  static_cast<void>(actor.player->advance(static_cast<float>(seconds)));
}

bool ActorAnimation::animateScripted(FieldActor& actor, double seconds) {
  const auto* scripted = core_.world.registry().try_get<game::field::ScriptedActor>(actor.entity);
  if (scripted == nullptr || !scripted->clip) {
    if (actor.scriptedClip) {
      // The script let go: the motion's clip starts again.
      actor.scriptedClip.reset();
      actor.motion.reset();
    }
    return false;
  }
  if (actor.scriptedClip != scripted->clip || actor.scriptedStarts != scripted->starts) {
    actor.scriptedClip = scripted->clip;
    actor.scriptedStarts = scripted->starts;
    actor.motion.reset();
    actor.player->play(*scripted->clip, ScriptedClipFadeSeconds);
  }
  // The script moves the character at the clip's own ground speed, so the clip plays at its speed.
  // The drawn clip drops its root translation: the field moves the character, by the script's glide
  // or, standing still, by the clip's root steps (Field::moveByClip).
  actor.player->setSpeed(1.0F);
  static_cast<void>(actor.player->advance(static_cast<float>(seconds)));
  return true;
}

bool ActorAnimation::animateFighter(FieldActor& actor) const {
  if (!actor.fighter) {
    return false;
  }
  actor.player->setSpeed(actor.fighter->pace);
  // A frozen clip stands on its frame (anim.c: tickAnimation skips an entity without animFlag 1).
  static_cast<void>(actor.player->advance(
      actor.fighter->frozen ? 0.0F : static_cast<float>(core_.frame.fighterSeconds)));
  // Smooth motion draws the clip between the last two ticks (battle_glide.hpp: ClipTween).
  actor.clipTween.follow(*actor.player, core_.frame.fighterSeconds > 0.0,
                         core_.frame.tickSeconds * static_cast<double>(actor.fighter->pace));
  if (core_.frame.drawAhead && core_.field->smoothMotion()) {
    actor.clipTween.pose(*actor.model, core_.frame.drawAlpha);
  }
  return true;
}

} // namespace dwe::app
