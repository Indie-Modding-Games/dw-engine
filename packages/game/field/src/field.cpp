#include <dwe/game/field/field.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

#include "motion/GroundMath.hpp"
#include "motion/PartnerClips.hpp"

namespace dwe::game::field {

namespace {

using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

} // namespace

Field::Field(scene::World& world, FieldRules rules, ScriptWarpSetup scriptWarps)
    : world_(&world), rules_(std::move(rules)), scriptWarps_(std::move(scriptWarps.warps)),
      facts_(std::move(scriptWarps.facts)), writeTrigger_(std::move(scriptWarps.writeTrigger)),
      unknownPolicy_(scriptWarps.unknownPolicy), explore_(scriptWarps.explore),
      hasMap_(std::move(scriptWarps.hasMap)), player_(world.create()), partner_(world.create()),
      npcs_(world, rules_.npc, rules_.transition.frameSeconds),
      follow_(static_cast<std::int32_t>(std::lround(rules_.partner.mover.radius)),
              defaultPartnerClips(rules_.partner.mover, rules_.transition.frameSeconds)) {
  follow_.setGestureWait(rules_.partner.gestureIdlePlays);
  entt::registry& registry = world_->registry();
  registry.emplace<Transform>(player_);
  registry.emplace<scene::ModelRef>(player_, rules_.player.model);
  registry.emplace<AnimationIntent>(player_);
  registry.emplace<scene::PlayerTag>(player_, HostPlayerId);
  registry.emplace<Transform>(partner_);
  registry.emplace<scene::ModelRef>(partner_, rules_.partner.mover.model);
  registry.emplace<AnimationIntent>(partner_);
  registry.emplace<scene::PartnerTag>(partner_, HostPlayerId);
}

bool Field::worldHeld() const {
  return leaving_ || pendingChange_ || waitingForMap_ || choice_ || mapId_.empty() || scriptHeld_ ||
         careHeld_ || itemHold_ != ItemHold::None;
}

void Field::tick(float seconds) {
  const bool held = startTick(seconds);
  const bool wasFree = std::exchange(freeTick_, false);
  const bool wasFollowing = std::exchange(partnerFollowing_, false);
  world_->registry().get<AnimationIntent>(partner_) = {};
  // The overlap watch looks at the ticks the player moves freely only; a hold starts it over.
  if (held) {
    overlapWatch_.clear();
    // Held, the player has no click-to-move target to walk on to once let go.
    dropMoveTarget();
  }
  if (tickHeld(seconds, wasFollowing)) {
    return;
  }
  // The release rule (releaseHandoff): after a script the partner first makes room on foot; right
  // after a load it runs at once, before the player can touch an enemy the map put on him.
  if (separationDue_ && (!partnerMakesRoom_ || playerYieldsToNpcs_)) {
    separateActors(*std::exchange(separationDue_, std::nullopt));
  }
  if (fadeInHolds(seconds)) {
    return;
  }
  tickFree(seconds, wasFree, wasFollowing);
}

bool Field::startTick(float seconds) {
  triggerSteps_.clear();
  cellSections_.clear();
  confirmSection_.reset();
  npcs_.clearContacts();
  gameTimeRan_ = false;
  // Every character starts its tick here, the NPCs too: while a map change fades out or waits for
  // its map their own tick does not run, and a transform left as an older tick left it would draw
  // a move that is not happening.
  beginTicks(seconds);
  const bool held = worldHeld();
  if (held) {
    resetOtherPlayerMotion(true);
  } else {
    for (PlayerRuntime& player : otherPlayers_) {
      world_->registry().get<AnimationIntent>(player.fieldPlayer.entity) = {};
    }
  }
  // A driven guest is where its owner says on every tick of this map, held or not: its owner's
  // world does not hold it with the host's scripts.
  if (!leaving_ && !pendingChange_ && !waitingForMap_ && !mapId_.empty()) {
    placeDrivenPlayers();
  }
  return held;
}

bool Field::tickHeld(float seconds, bool wasFollowing) {
  if (leaving_) {
    walkOut(seconds);
    return true;
  }
  if (pendingChange_ || waitingForMap_ || choice_ || mapId_.empty()) {
    world_->registry().get<AnimationIntent>(player_) = {};
    return true;
  }
  if (npcs_.takeArrivals()) {
    requestSeparation("npc on the map or let go");
  }
  if (scriptHeld_) {
    // A press made while held is the script's, not the cell's.
    input_.confirm = false;
    tickScripted(seconds);
    return true;
  }
  if (careHeld_) {
    input_.confirm = false;
    tickCare(seconds);
    return true;
  }
  if (itemHold_ != ItemHold::None) {
    tickItemHold(seconds, wasFollowing);
    return true;
  }
  return false;
}

bool Field::fadeInHolds(float seconds) {
  if (!fadeInSeconds_) {
    return false;
  }
  // tamer.c: tamerTickChangeMap gives the player back control on the fade in's last frame
  // (FADE_IN_CURRENT reaching 20); fade.c: renderFadeIn still draws that frame and ends on the
  // next.
  *fadeInSeconds_ += seconds;
  const std::int32_t frame = fadeFrame(*fadeInSeconds_);
  if (frame > fadeInFrames_) {
    endFadeIn();
    return false;
  }
  if (frame >= fadeInFrames_ || !fadeInHolds_) {
    return false;
  }
  dropMoveTarget();
  world_->registry().get<AnimationIntent>(player_) = {};
  resetOtherPlayerMotion(true);
  tickNpcs(seconds, false);
  overlapWatch_.clear();
  return true;
}

void Field::tickFree(float seconds, bool wasFree, bool wasFollowing) {
  entt::registry& registry = world_->registry();
  // clock.c: tickGameClock runs while the player plays.
  gameTimeRan_ = true;
  freeTick_ = true;
  // A load's release rule for the player (yieldPlayerToNpcsOnLoad) lasts until he moves: the
  // map's entry script spawns its NPCs on the ticks after the first free one.
  if (glm::length(input_.stick) > 0.0F || input_.moveTarget) {
    playerYieldsToNpcs_ = false;
  }
  if (!wasFree) {
    // Held, the characters played what the hold gave them: the next press starts a clip again.
    playerMotion_ = Motion::Idle;
    partnerIntent_ = {};
    frameClock_ = rules_.transition.frameSeconds;
  }
  const std::int32_t frames = takeFrames(seconds);
  // tamer.c: tamerTickWalkingState keeps the way back before it moves the player.
  playerTrail_.tick(assets::collisionCellAt(registry.get<Transform>(player_).position), collision_);
  movePlayer(frames);
  tickOtherPlayers(seconds);
  // tamer.c: checkMapInteraction: an NPC's section starts the script, so a confirm cell's section
  // that frame finds a script running and is dropped.
  if (touchNpcs()) {
    input_.confirm = false;
  }
  checkTriggers();
  checkConfirm();
  if (frames == 0) {
    partnerFollowing_ = wasFollowing;
  }
  movePartnerFrames(frames);
  moveOtherPartners(frames);
  tickNpcs(seconds, true);
  watchOverlaps(seconds);
}

void Field::tickNpcs(float seconds, bool playerFree) {
  entt::registry& registry = world_->registry();
  NpcSurroundings surroundings{
      .player = {.centre = ground(registry.get<Transform>(player_).position),
                 .half = rules_.player.radius},
      .partner = {.centre = ground(registry.get<Transform>(partner_).position),
                  .half = rules_.partner.mover.radius},
      .otherPlayers = {},
      .playerFree = playerFree};
  for (const PlayerRuntime& player : otherPlayers_) {
    surroundings.otherPlayers.push_back(
        {.centre = ground(registry.get<Transform>(player.fieldPlayer.entity).position),
         .half = rules_.player.radius});
  }
  npcs_.tick(seconds, collision_, surroundings);
  applyClipRootMotion(seconds);
}

CharacterState Field::player() const {
  const auto& transform = world_->registry().get<Transform>(player_);
  return {.position = transform.position,
          .yaw = transform.yaw,
          .motion = world_->registry().get<AnimationIntent>(player_).motion,
          .placements = transform.placements};
}

void Field::startGlide(FrameGlide& glide, scene::Entity entity) const {
  const auto& transform = world_->registry().get<Transform>(entity);
  // From where it is drawn now, at the start of this tick: on a frame that starts early (a press
  // from standing) the last glide had not ended.
  glide.from = glidePose(glide, entity, 0.0F)
                   .value_or(scene::Pose{.position = transform.position, .yaw = transform.yaw});
  glide.seconds = 0.0F;
  glide.on = true;
}

void Field::endGlide(FrameGlide& glide, scene::Entity entity) const {
  const auto& transform = world_->registry().get<Transform>(entity);
  glide.to = {.position = transform.position, .yaw = transform.yaw};
}

std::optional<scene::Pose> Field::glidePose(const FrameGlide& glide, scene::Entity entity,
                                            float alpha) const {
  const auto& transform = world_->registry().get<Transform>(entity);
  if (!glide.on || !fieldRan_ || transform.position != glide.to.position ||
      transform.yaw != glide.to.yaw) {
    return std::nullopt;
  }
  const float frame = rules_.transition.frameSeconds;
  const float done = std::clamp((glide.seconds + (alpha * tickSeconds_)) / frame, 0.0F, 1.0F);
  const float turn = std::remainder(glide.to.yaw - glide.from.yaw, Turn);
  return scene::Pose{.position = glm::mix(glide.from.position, glide.to.position, done),
                     .yaw = glide.from.yaw + (turn * done)};
}

scene::Pose Field::drawnPose(scene::Entity entity, float alpha) const {
  const auto& transform = world_->registry().get<Transform>(entity);
  if (!smoothMotion_) {
    return {.position = transform.position, .yaw = transform.yaw};
  }
  std::optional<scene::Pose> pose;
  if (entity == player_) {
    pose = glidePose(playerGlide_, entity, alpha);
  } else if (entity == partner_) {
    pose = glidePose(partnerGlide_, entity, alpha);
  }
  return pose.value_or(scene::interpolate(transform, alpha));
}

CharacterState Field::partner() const {
  const auto& transform = world_->registry().get<Transform>(partner_);
  return {.position = transform.position,
          .yaw = transform.yaw,
          .motion = world_->registry().get<AnimationIntent>(partner_).motion,
          .placements = transform.placements};
}

} // namespace dwe::game::field
