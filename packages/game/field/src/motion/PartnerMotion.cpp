#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/grid.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

#include "motion/GroundMath.hpp"
#include "motion/PartnerClips.hpp"

namespace dwe::game::field {

namespace {

using assets::CollisionCell;
using scene::AnimationIntent;
using scene::Motion;
using scene::Transform;

// The directions a partner making room tries, in turns from straight away from the player.
constexpr std::array<float, 5> RoomTurns = {0.0F, 0.125F, -0.125F, 0.25F, -0.25F};
// A partner nearer the camera than the player hides it unless this fraction of the two's touching
// distance to a side of the camera's line to the player.
constexpr float HiddenFraction = 0.75F;

} // namespace

void Field::setPartnerClips(assets::ClipMotions clips) {
  // A script's clip carries the partner by the same root motion (moveByClip).
  if (!clips.empty()) {
    world_->registry().emplace_or_replace<CharacterClipMotions>(
        partner_, std::make_shared<const assets::ClipMotions>(clips));
  }
  follow_.setClips(clips.empty()
                       ? defaultPartnerClips(rules_.partner.mover, rules_.transition.frameSeconds)
                       : std::move(clips));
}

std::optional<PartnerClip> Field::partnerFollowClip() const {
  if (!partnerFollowing_ && !scriptHeld_) {
    return std::nullopt;
  }
  return follow_.clip();
}

void Field::playPartnerFrom(std::int32_t clip, std::size_t frame, OriginalPoint fraction) {
  syncPartnerFollow();
  follow_.playFrom(clip, frame, fraction);
  partnerFollowing_ = true;
  world_->registry().get<AnimationIntent>(partner_) = {.motion = motionOfClip(clip),
                                                       .speedScale = 1.0F};
  partnerIntent_ = world_->registry().get<AnimationIntent>(partner_);
}

void Field::movePartnerFrames(std::int32_t frames) {
  auto& animation = world_->registry().get<AnimationIntent>(partner_);
  if (frames == 0) {
    animation = partnerIntent_;
    return;
  }
  startGlide(partnerGlide_, partner_);
  for (std::int32_t frame = 0; frame < frames; ++frame) {
    movePartner(rules_.transition.frameSeconds);
  }
  endGlide(partnerGlide_, partner_);
  partnerIntent_ = animation;
}

void Field::movePartner(float seconds) {
  entt::registry& registry = world_->registry();
  const glm::vec3 playerPosition = registry.get<Transform>(player_).position;
  const PartnerRules& rules = rules_.partner;
  partnerFollowing_ = false;
  // The engine's rescue of a partner left far behind (a sulking partner walks while the player
  // runs, partner.c: partnerTickWalking): it comes back from just off the screen's edge, so it is
  // never seen to jump (the original brings it there from off screen, map.c:
  // tickPartnerWaypoints).
  const glm::vec3 partnerPosition = registry.get<Transform>(partner_).position;
  if (groundDistance(partnerPosition, playerPosition) > rules.teleportDistance) {
    if (!offScreen_) {
      placePartnerNearPlayer();
      return;
    }
    // One still in view walks on, as in the original.
    if (offScreen_(partnerPosition) && placePartnerOffScreen()) {
      return;
    }
  }
  if (partnerMakesRoom_ && makeRoomForPlayer(seconds)) {
    return;
  }
  syncPartnerFollow();
  const OriginalPoint before = follow_.position();
  const float height = registry.get<Transform>(partner_).position.y;
  const float radius = rules.mover.radius;
  PartnerFollow::Frame frame = followFrame(playerPosition, height, radius);
  frame.mood = partnerMood_;
  follow_.tick(frame);
  showPartnerFollow();
  partnerFollowing_ = true;
  const Motion motion = motionOfClip(follow_.clip().id);
  registry.get<AnimationIntent>(partner_) = {.motion = motion, .speedScale = 1.0F};
  // A walk that goes nowhere for a while (against a wall or turning aside on the spot) is taken
  // next to the player.
  const bool stuck = motion != Motion::Idle && follow_.position() == before;
  partnerStuckSeconds_ = stuck ? partnerStuckSeconds_ + seconds : 0.0F;
  if (partnerStuckSeconds_ > rules.stuckSeconds) {
    placePartnerNearPlayer();
  }
}

PartnerFollow::Frame Field::followFrame(glm::vec3 playerPosition, float height,
                                        float radius) const {
  return {.map = &collision_,
          .player = originalPointOf(playerPosition),
          .playerRadius = static_cast<std::int32_t>(std::lround(rules_.player.radius)),
          .npcBlocks =
              [this, height, radius](OriginalPoint from, OriginalPoint to) {
                return npcs_.blocks(worldPointOf(from, height), worldPointOf(to, height), radius);
              },
          .mood = {},
          .randomBelow = partnerRandom_};
}

void Field::syncPartnerFollow() {
  const auto& transform = world_->registry().get<Transform>(partner_);
  if (followPose_ && followPose_->position == transform.position &&
      followPose_->yaw == transform.yaw) {
    return;
  }
  follow_.place(originalPointOf(transform.position), assets::yawToOriginal(transform.yaw));
  followPose_ = scene::Pose{.position = transform.position, .yaw = transform.yaw};
}

void Field::showPartnerFollow() {
  auto& transform = world_->registry().get<Transform>(partner_);
  transform.position = worldPointOf(follow_.position(), transform.position.y);
  transform.yaw = std::remainder(assets::yawFromOriginal(follow_.rotation()), Turn);
  followPose_ = scene::Pose{.position = transform.position, .yaw = transform.yaw};
}

bool Field::makeRoomForPlayer(float seconds) {
  // The engine's: the original's partner stays where a script or talk left it until the player
  // walks out of its stopping distance (partner.c:971, its closeness), against the player,
  // inside the NPC it talked to, or between the camera and the player, hiding it. Here, while the
  // player stands, it first walks off to halfway between touching the player and its stopping
  // distance, and out of the camera's line to the player, then follows as the original.
  entt::registry& registry = world_->registry();
  auto& transform = registry.get<Transform>(partner_);
  const glm::vec3 playerPosition = registry.get<Transform>(player_).position;
  const PartnerRules& rules = rules_.partner;
  const float radius = rules.mover.radius;
  const float touching = rules_.player.radius + radius;
  const float stops = rules.walkDistance * radius;
  const float roomy = (touching + stops) / 2.0F;
  const glm::vec2 away = ground(transform.position) - ground(playerPosition);
  const float distance = glm::length(away);
  const glm::vec2 side{-cameraView_.y, cameraView_.x};
  const float across = glm::dot(away, side);
  const bool hides =
      glm::dot(away, cameraView_) < 0.0F && std::abs(across) < touching * HiddenFraction;
  const bool tight = distance < roomy || npcs_.overlaps(transform.position, radius);
  // Once the player walks off, the partner follows it as the original.
  const bool playerMoves = registry.get<AnimationIntent>(player_).motion != Motion::Idle;
  if ((!tight && !hides) || distance >= stops || playerMoves) {
    partnerMakesRoom_ = false;
    return false;
  }
  const glm::vec2 straight =
      distance > 0.0F ? away / distance : -ground(assets::forwardOfYaw(transform.yaw));
  const float expected = rules.mover.walkSpeed * seconds;
  const float step = hides || distance >= roomy ? expected : std::min(expected, roomy - distance);
  std::vector<glm::vec2> headings;
  if (hides) {
    headings.push_back(across < 0.0F ? -side : side);
  }
  for (const float turn : RoomTurns) {
    const float angle = turn * Turn;
    headings.emplace_back((straight.x * std::cos(angle)) - (straight.y * std::sin(angle)),
                          (straight.x * std::sin(angle)) + (straight.y * std::cos(angle)));
  }
  for (const glm::vec2 heading : headings) {
    const GridMove move = moveOnGrid(collision_, transform.position, heading * step, radius);
    if (npcs_.blocks(transform.position, move.position, radius) ||
        groundDistance(move.position, transform.position) < step * StuckFraction ||
        groundDistance(move.position, playerPosition) <= distance) {
      continue;
    }
    transform.position = move.position;
    transform.yaw = assets::yawOfDirection({heading.x, 0.0F, heading.y});
    registry.get<AnimationIntent>(partner_) = {.motion = Motion::Walk, .speedScale = 1.0F};
    partnerStuckSeconds_ = 0.0F;
    return true;
  }
  // Walled in: it stays, as the original does.
  core::logDebug("[port:partner] no room to step away from the player: the partner stays {:.0f} "
                 "from it",
                 distance);
  partnerMakesRoom_ = false;
  return false;
}

bool Field::placePartnerAt(const assets::SpawnPoint& spot) {
  const float radius = rules_.partner.mover.radius;
  // entityCheckCollision there looks for an NPC under the partner; the player may stand close.
  const GroundSquare there{.centre = ground(spot.position), .half = radius};
  const std::vector<Body> others = bodies();
  const bool clear = std::ranges::none_of(
      others, [&](const Body& body) { return body.who >= 2 && overlaps(there, squareOf(body)); });
  // The original puts it back without looking at the grid; a spot inside a wall (a save edited by
  // hand or from another map) is the only one refused.
  if (!clear || collision_.isBlocked(assets::collisionCellAt(spot.position))) {
    core::logDebug(
        "[port:field] initializeLoadedMap (main.c:3803): the partner's saved spot ({:.0f}, "
        "{:.0f}) is taken, it stands next to the player",
        spot.position.x, spot.position.z);
    return false;
  }
  entt::registry& registry = world_->registry();
  scene::place(registry.get<Transform>(partner_), spot.position, spot.yaw);
  registry.get<AnimationIntent>(partner_) = {};
  follow_.forgetTrail(originalPointOf(registry.get<Transform>(player_).position));
  partnerStuckSeconds_ = 0.0F;
  partnerFollowing_ = false;
  core::logDebug("[port:field] initializeLoadedMap (main.c:3803): the partner back at its saved "
                 "spot ({:.0f}, {:.0f})",
                 spot.position.x, spot.position.z);
  return true;
}

bool Field::placePartnerOffScreen() {
  // map.c: getClosestTileOffScreen: a line of cells from the player's toward the partner's, one
  // step along the longer axis and the shorter one's share carried in an accumulator; the first
  // cell off screen. The engine also wants it free, in a clear line from the player and a cell
  // nearer than the partner already is.
  entt::registry& registry = world_->registry();
  const glm::vec3 player = registry.get<Transform>(player_).position;
  const glm::vec3 partner = registry.get<Transform>(partner_).position;
  const float nearer = groundDistance(partner, player) - assets::CollisionCellSize;
  const assets::CollisionCell from = assets::originalCellAt(player);
  const assets::CollisionCell to = assets::originalCellAt(partner);
  const std::optional<assets::CollisionCell> offScreen =
      walkCellLine(from, to, [this](assets::CollisionCell cell) {
        return offScreen_(assets::collisionCellCenter(cell));
      });
  if (!offScreen) {
    return false;
  }
  const float radius = rules_.partner.mover.radius;
  const assets::CollisionCell cell = *offScreen;
  const glm::vec3 centre = assets::collisionCellCenter(cell);
  if (groundDistance(centre, player) > nearer || !fitsOnGrid(collision_, centre, radius) ||
      !isLineClear(collision_, player, centre, 0.0F)) {
    return false;
  }
  glm::vec3 chosen = centre;
  chosen.y = player.y;
  scene::place(registry.get<Transform>(partner_), chosen, assets::yawOfDirection(player - chosen));
  registry.get<AnimationIntent>(partner_) = {};
  follow_.forgetTrail(originalPointOf(player));
  partnerStuckSeconds_ = 0.0F;
  partnerFollowing_ = false;
  ++partnerTeleports_;
  core::logDebug("[port:field] getClosestTileOffScreen (map.c): the partner, too far, comes back "
                 "from cell ({}, {}), {:.0f} from the player",
                 cell.column, cell.row, groundDistance(chosen, player));
  return true;
}

void Field::placePlayerWithPartner(assets::SpawnPoint spot) {
  placeAt(player_, spot.position, spot.yaw);
  lastPlayerCell_ = assets::collisionCellAt(spot.position);
  playerTrail_.enter(lastPlayerCell_);
  lastTrigger_ = collision_.trigger(assets::originalCellAt(spot.position)).value_or(0);
  follow_.forgetTrail(originalPointOf(spot.position));
  if (!scriptedClipOf(partner_)) {
    placePartnerNearPlayer();
  }
}

void Field::placePartnerNearPlayer() {
  entt::registry& registry = world_->registry();
  const auto& player = registry.get<Transform>(player_);
  const float radius = rules_.partner.mover.radius;
  std::vector<glm::vec3> candidates{
      player.position - (assets::forwardOfYaw(player.yaw) * rules_.partner.spawnDistance)};
  for (const CollisionCell cell : std::views::reverse(follow_.trail())) {
    candidates.push_back(assets::collisionCellCenter(cell));
  }
  candidates.push_back(assets::collisionCellCenter(lastPlayerCell_));
  for (const auto& [dx, dz] : GridNeighbours) {
    const glm::vec3 offset{static_cast<float>(dx), 0.0F, static_cast<float>(dz)};
    candidates.push_back(player.position + (offset * rules_.partner.spawnDistance));
  }
  glm::vec3 chosen = player.position;
  const std::vector<Body> others = bodies();
  const auto clearOfOthers = [&](glm::vec3 candidate) {
    const GroundSquare there{.centre = ground(candidate), .half = radius};
    return std::ranges::none_of(
        others, [&](const Body& body) { return body.who != 1 && overlaps(there, squareOf(body)); });
  };
  for (const glm::vec3 candidate : candidates) {
    if (fitsOnGrid(collision_, candidate, radius) &&
        isLineClear(collision_, player.position, candidate, 0.0F) && clearOfOthers(candidate)) {
      chosen = candidate;
      break;
    }
  }
  chosen.y = player.position.y;
  scene::place(registry.get<Transform>(partner_), chosen,
               assets::yawOfDirection(player.position - chosen));
  registry.get<AnimationIntent>(partner_) = {};
  follow_.forgetTrail(originalPointOf(player.position));
  partnerStuckSeconds_ = 0.0F;
  partnerFollowing_ = false;
  ++partnerTeleports_;
}

} // namespace dwe::game::field
