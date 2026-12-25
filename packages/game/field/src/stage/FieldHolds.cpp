#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <FieldHolds.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "motion/PartnerClips.hpp"
#include "script_messages.hpp"
#include "tick/FieldTick.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

} // namespace

bool FieldHolds::worldHeld() const {
  return field_->transition().mapChangePending() || field_->triggers().exploration().choice() ||
         field_->terrain().mapId().empty() || script_ || care_ || item_ != ItemHold::None;
}

bool FieldHolds::tick(float seconds, bool wasFollowing) {
  if (script_) {
    field_->actors().host().input().confirm = false;
    tickScripted(seconds);
    // A care scene the script cut into still gets its walk done: the scene ends and the script,
    // which may be waiting for what comes after it, goes on.
    if (care_) {
      field_->actors().care().tick(seconds);
    }
    return true;
  }
  if (care_) {
    field_->actors().host().input().confirm = false;
    tickCare(seconds);
    return true;
  }
  if (item_ != ItemHold::None) {
    tickItemHold(seconds, wasFollowing);
    return true;
  }
  return field_->stage().ride().tick(seconds);
}

void FieldHolds::holdForScript(bool held) {
  if (held == script_) {
    return;
  }
  script_ = held;
  entt::registry& registry = bodies_->world->registry();
  core::logDebug("{}", core::formatMessage(script_messages::Held, held));
  if (held) {
    // script_interp.c: scriptPauseGame stops following the player: the camera stays put.
    field_->stage().camera().hold();
    field_->actors().host().walk().target().clear();
    // A held partner stands on its idle clip until the script picks one (partner.c:
    // partnerTickIdle, partner state 11, which scriptPauseGame sets through
    // setMovementEnabled(1, 1), as callDigimonRoutine's routines 1, 5, 6 and 8 do): no follow and
    // no gesture while the script runs, however long the talk lasts.
    registry.emplace_or_replace<ScriptedActor>(bodies_->player);
    registry.emplace_or_replace<ScriptedActor>(bodies_->partner);
    field_->actors().partner().follow().standHeld();
  } else {
    // script_interp.c: tickScript gives control, the camera and the clock back.
    field_->stage().camera().release();
    registry.remove<ScriptedActor>(bodies_->player);
    registry.remove<ScriptedActor>(bodies_->partner);
    // tamer.c and partner.c start their own clips again: a script's clip no longer carries them.
    registry.remove<ClipRootMotion>(bodies_->player);
    registry.remove<ClipRootMotion>(bodies_->partner);
    field_->stage().ride().sit();
    // The NPCs the script drove stop gliding; one whose script animation is over (setActiveAnim
    // back to 0) is the NPCs' own again, and one still on its animation keeps it, as
    // NPC_ACTIVE_ANIM stays in the original until a script sets it back.
    std::vector<std::pair<scene::Entity, std::int32_t>> scripted;
    for (const auto [entity, tag, actor] : registry.view<NpcTag, ScriptedActor>().each()) {
      scripted.emplace_back(entity, tag.scriptId);
    }
    for (const auto& [entity, scriptId] : scripted) {
      if (field_->npcs().scripts().scriptedAnimationOf(scriptId).value_or(0) == 0) {
        registry.remove<ScriptedActor>(entity);
        registry.remove<ClipRootMotion>(entity);
      } else {
        registry.get<ScriptedActor>(entity).velocity = {};
      }
    }
    // The original leaves the partner where the script did, even against the player or inside an
    // NPC after a talk; the engine has it make room first (PartnerPlacement::makeRoom), then the
    // release rule moves whoever still stands in someone (releaseHandoff).
    field_->actors().partner().placement().makesRoom() = true;
    field_->actors().spacing().releaseHandoff("script");
  }
  registry.get<AnimationIntent>(bodies_->player) = {};
  registry.get<AnimationIntent>(bodies_->partner) = {};
}

void FieldHolds::tickScripted(float seconds) {
  entt::registry& registry = bodies_->world->registry();
  registry.get<AnimationIntent>(bodies_->player) = {};
  // The characters a script holds glide where it drives them; the player's and the partner's
  // transforms began this tick in Field::tick. The NPCs' begin here too: their own tick does not
  // run while the script holds the field, and a transform left on the tick the hold started draws
  // the NPC between that spot and where the script walks it (overworld.c: the NPC's place is its
  // position each frame, with nothing in between).
  field_->npcs().walk().beginTick();
  field_->stage().script().tick(seconds);
  field_->stage().camera().tick(seconds);
  // A scripted map change's fade in runs on while the script holds the player (map.c:
  // scriptTickChangeMap).
  field_->transition().fade().tick(seconds);
}

void FieldHolds::holdForCare(bool held, CareClock clock) {
  if (held) {
    careClock_ = clock;
  }
  if (held == care_) {
    return;
  }
  care_ = held;
  field_->actors().care().stop();
  if (held) {
    // The scene has the two of them on the ground.
    field_->stage().ride().dismount();
  }
  if (!held && !script_) {
    // partner.c: setCameraFollowPlayer.
    field_->stage().camera().release();
  }
  standPlayer();
  entt::registry& registry = bodies_->world->registry();
  const Motion partnerMotion = registry.get<AnimationIntent>(bodies_->partner).motion;
  registry.get<AnimationIntent>(bodies_->partner) = {};
  core::logDebug("[port:care] tamerSetState({}) (partner.c: the care scenes hold the player)",
                 held ? "6" : "0");
  if (!held) {
    field_->actors().spacing().releaseHandoff("care");
    // partner.c: tickPartnerToilet sub state 4 lets the script go with the walk clip still on, and
    // partnerTickWalking (state 1) goes on from it: a partner let go walking walks on, it does not
    // stand first.
    if (!script_ && (partnerMotion == Motion::Walk || partnerMotion == Motion::Run)) {
      // On the clip's frame the walk got to: its pass goes on before the follow picks another.
      const auto frame = static_cast<std::size_t>(std::lround(
          field_->actors().care().clipSeconds() / bodies_->rules.transition.frameSeconds));
      field_->actors().partner().playFrom(
          partnerMotion == Motion::Run ? PartnerRunClip : PartnerWalkClip, frame, {});
    }
  }
}

void FieldHolds::standPlayer() {
  field_->actors().host().walk().target().clear();
  field_->actors().partner().placement().stuckSeconds() = 0.0F;
  bodies_->world->registry().get<AnimationIntent>(bodies_->player) = {};
}

void FieldHolds::tickCare(float seconds) {
  // clock.c: tickGameClock runs: the partner states that hold the player keep the game time, but
  // the sleep's (partner.c: partnerTickSleep, stopGameTime).
  field_->actors().timing().gameTimeRan() = careClock_ == CareClock::Runs;
  entt::registry& registry = bodies_->world->registry();
  // tamer.c: tamerTickIdle: the partner's care holds the player (its state 6), who stands with
  // animation 0 until let go.
  registry.get<AnimationIntent>(bodies_->player) = {};
  field_->actors().care().tick(seconds);
  field_->stage().camera().tick(seconds);
  tickNpcs(*field_, seconds, false);
  field_->transition().fade().tick(seconds);
}

void FieldHolds::holdForItem(ItemHold hold) {
  if (hold == item_) {
    return;
  }
  std::int32_t state = 0;
  if (hold == ItemHold::Ground) {
    state = 7;
  } else if (hold == ItemHold::Chest) {
    state = 14;
  }
  core::logDebug("[port:field_items] tamerSetState({})", state);
  item_ = hold;
  standPlayer();
  if (hold == ItemHold::Chest) {
    bodies_->world->registry().get<AnimationIntent>(bodies_->partner) = {};
    field_->actors().partner().follow().standHeld();
  }
}

void FieldHolds::tickItemHold(float seconds, bool wasFollowing) {
  // clock.c: tickGameClock runs on: the notice holds the player's state only.
  field_->actors().timing().gameTimeRan() = true;
  // The notice takes the presses: none walks the player or reaches a cell or an NPC.
  field_->actors().host().input() = {};
  entt::registry& registry = bodies_->world->registry();
  field_->actors().host().walk().motion() = Motion::Idle;
  registry.get<AnimationIntent>(bodies_->player) = {};
  if (item_ == ItemHold::Ground) {
    // partner.c: partnerTickNormal goes on while tamerTickPickupItem holds the player: the partner
    // follows and turns to the player as it does while the player stands.
    const std::int32_t frames = field_->actors().host().takeFrames(seconds);
    if (frames == 0) {
      field_->actors().partner().following() = wasFollowing;
    }
    field_->actors().partner().moveFrames(frames);
  }
  // overworld.c: NPCEntityTickOverworld walks the NPCs on; their talks and touches wait for the
  // player's state 0.
  tickNpcs(*field_, seconds, false);
}

} // namespace dwe::game::field
