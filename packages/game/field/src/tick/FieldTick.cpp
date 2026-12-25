#include "tick/FieldTick.hpp"

#include <Field.hpp>

#include <cstdint>

#include "motion/GroundMath.hpp"
#include "motion/GuestMotion.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

} // namespace

bool startTick(Field& field, float seconds) {
  const FieldBodies& bodies = field.bodies();
  FieldCharacters& actors = field.actors();
  field.triggers().events().clear();
  field.npcs().talk().clearContacts();
  // Every character starts its tick here, the NPCs too: while a map change fades out or waits for
  // its map their own tick does not run, and a transform left as an older tick left it would draw
  // a move that is not happening.
  actors.timing().beginTick(seconds);
  const bool held = field.stage().holds().worldHeld();
  if (held) {
    resetGuestMotion(field, true);
  } else {
    for (GuestPlayer& player : actors.guests().players()) {
      bodies.world->registry().get<AnimationIntent>(player.entity) = {};
    }
  }
  // A driven guest is where its owner says on every tick of this map, held or not: its owner's
  // world does not hold it with the host's scripts.
  if (!field.transition().mapChangePending() && !field.terrain().mapId().empty()) {
    placeDrivenGuests(field);
  }
  return held;
}

bool tickHeld(Field& field, float seconds, bool wasFollowing) {
  const FieldBodies& bodies = field.bodies();
  FieldCharacters& actors = field.actors();
  if (field.transition().walkOut(seconds)) {
    return true;
  }
  if (field.transition().mapChangePending() || field.triggers().exploration().choice() ||
      field.terrain().mapId().empty()) {
    bodies.world->registry().get<AnimationIntent>(bodies.player) = {};
    return true;
  }
  if (field.npcs().scripts().takeArrivals()) {
    actors.spacing().requestSeparation("npc on the map or let go");
  }
  // A press made while held is the script's or the scene's, not the cell's.
  return field.stage().holds().tick(seconds, wasFollowing);
}

bool fadeInHolds(Field& field, float seconds) {
  const FieldBodies& bodies = field.bodies();
  FieldCharacters& actors = field.actors();
  if (!field.transition().fade().holdsPlayer(seconds)) {
    return false;
  }
  actors.host().dropMoveTarget();
  bodies.world->registry().get<AnimationIntent>(bodies.player) = {};
  resetGuestMotion(field, true);
  tickNpcs(field, seconds, false);
  actors.spacing().watch().clear();
  return true;
}

void tickFree(Field& field, float seconds, bool wasFree, bool wasFollowing) {
  const FieldBodies& bodies = field.bodies();
  FieldCharacters& actors = field.actors();
  entt::registry& registry = bodies.world->registry();
  // clock.c: tickGameClock runs while the player plays.
  actors.timing().gameTimeRan() = true;
  actors.timing().playerFree() = true;
  // A load's release rule for the player (yieldPlayerToNpcsOnLoad) lasts until he moves: the
  // map's entry script spawns its NPCs on the ticks after the first free one.
  if (glm::length(actors.host().input().stick) > 0.0F || actors.host().input().moveTarget) {
    actors.spacing().yields() = false;
  }
  if (!wasFree) {
    // Held, the characters played what the hold gave them: the next press starts a clip again.
    actors.host().walk().restart(bodies.rules.transition.frameSeconds);
    actors.partner().body().intent() = {};
  }
  const std::int32_t frames = actors.host().takeFrames(seconds);
  // tamer.c: tamerTickWalkingState keeps the way back before it moves the player.
  actors.host().trail().tick(
      assets::collisionCellAt(registry.get<Transform>(bodies.player).position),
      field.terrain().collision());
  actors.host().move(frames);
  tickGuests(field, seconds);
  // tamer.c: checkMapInteraction: an NPC's section starts the script, so a confirm cell's section
  // that frame finds a script running and is dropped.
  if (field.triggers().talk().touchNpcs()) {
    actors.host().input().confirm = false;
  }
  field.triggers().checkTriggers();
  field.triggers().checkConfirm();
  field.stage().pushes().tick(
      frames, stickStep(field.stage().camera(), actors.host().input(), bodies.rules.input.deadZone)
                  .direction);
  if (frames == 0) {
    actors.partner().following() = wasFollowing;
  }
  actors.partner().moveFrames(frames);
  moveGuestPartners(field, frames);
  tickNpcs(field, seconds, true);
  actors.spacing().watch().watch(field, seconds);
}

void tickNpcs(Field& field, float seconds, bool playerFree) {
  const FieldBodies& bodies = field.bodies();
  FieldCharacters& actors = field.actors();
  entt::registry& registry = bodies.world->registry();
  NpcSurroundings surroundings{
      .player = {.centre = ground(registry.get<Transform>(bodies.player).position),
                 .half = bodies.rules.player.radius},
      .partner = {.centre = ground(registry.get<Transform>(bodies.partner).position),
                  .half = bodies.rules.partner.mover.radius},
      .otherPlayers = {},
      .playerFree = playerFree,
      .fadingIn = field.transition().fade().coming()};
  for (const GuestPlayer& player : actors.guests().players()) {
    surroundings.otherPlayers.push_back(
        {.square = {.centre = ground(registry.get<Transform>(player.entity).position),
                    .half = bodies.rules.player.radius},
         .arriving = player.arriving});
  }
  field.npcs().walk().tick(seconds, field.terrain().collision(), surroundings);
  field.stage().script().applyClipRootMotion(seconds);
}

} // namespace dwe::game::field
