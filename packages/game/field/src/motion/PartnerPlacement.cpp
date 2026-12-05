#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldGrid.hpp>
#include <PartnerPlacement.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <ranges>
#include <vector>

#include "motion/Bodies.hpp"
#include "motion/GroundMath.hpp"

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

void PartnerPlacement::settle(glm::vec3 player) {
  field_->actors().partner().follow().trail().forget(originalPointOf(player));
  stuckSeconds_ = 0.0F;
  field_->actors().partner().following() = false;
}

bool PartnerPlacement::makeRoom(float seconds) {
  // The engine's: the original's partner stays where a script or talk left it until the player
  // walks out of its stopping distance (partner.c:971, its closeness), against the player,
  // inside the NPC it talked to, or between the camera and the player, hiding it. Here, while the
  // player stands, it first walks off to halfway between touching the player and its stopping
  // distance, and out of the camera's line to the player, then follows as the original.
  entt::registry& registry = bodies_->world->registry();
  auto& transform = registry.get<Transform>(bodies_->partner);
  const glm::vec3 playerPosition = registry.get<Transform>(bodies_->player).position;
  const PartnerRules& rules = bodies_->rules.partner;
  const float radius = rules.mover.radius;
  const float touching = bodies_->rules.player.radius + radius;
  const float stops = rules.walkDistance * radius;
  const float roomy = (touching + stops) / 2.0F;
  const glm::vec2 away = ground(transform.position) - ground(playerPosition);
  const float distance = glm::length(away);
  const glm::vec2 view = field_->stage().camera().view();
  const glm::vec2 side{-view.y, view.x};
  const float across = glm::dot(away, side);
  const bool hides = glm::dot(away, view) < 0.0F && std::abs(across) < touching * HiddenFraction;
  const bool tight = distance < roomy || field_->npcs().walk().overlaps(transform.position, radius);
  // Once the player walks off, the partner follows it as the original.
  const bool playerMoves = registry.get<AnimationIntent>(bodies_->player).motion != Motion::Idle;
  if ((!tight && !hides) || distance >= stops || playerMoves) {
    makesRoom_ = false;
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
    const GridMove move =
        moveOnGrid(field_->terrain().collision(), transform.position, heading * step, radius);
    if (field_->npcs().walk().blocks(transform.position, move.position, radius) ||
        groundDistance(move.position, transform.position) < step * StuckFraction ||
        groundDistance(move.position, playerPosition) <= distance) {
      continue;
    }
    transform.position = move.position;
    transform.yaw = assets::yawOfDirection({heading.x, 0.0F, heading.y});
    registry.get<AnimationIntent>(bodies_->partner) = {.motion = Motion::Walk, .speedScale = 1.0F};
    stuckSeconds_ = 0.0F;
    return true;
  }
  // Walled in: it stays, as the original does.
  core::logDebug("[port:partner] no room to step away from the player: the partner stays {:.0f} "
                 "from it",
                 distance);
  makesRoom_ = false;
  return false;
}

bool PartnerPlacement::placeAt(const assets::SpawnPoint& spot) {
  const float radius = bodies_->rules.partner.mover.radius;
  // entityCheckCollision there looks for an NPC under the partner; the player may stand close.
  const GroundSquare there{.centre = ground(spot.position), .half = radius};
  const bool clear = clearForPartner(*field_, there, FirstNpcWho);
  // The original puts it back without looking at the grid; a spot inside a wall (a save edited by
  // hand or from another map) is the only one refused.
  if (!clear || field_->terrain().collision().isBlocked(assets::collisionCellAt(spot.position))) {
    core::logDebug(
        "[port:field] initializeLoadedMap (main.c:3803): the partner's saved spot ({:.0f}, "
        "{:.0f}) is taken, it stands next to the player",
        spot.position.x, spot.position.z);
    return false;
  }
  entt::registry& registry = bodies_->world->registry();
  scene::place(registry.get<Transform>(bodies_->partner), spot.position, spot.yaw);
  registry.get<AnimationIntent>(bodies_->partner) = {};
  settle(registry.get<Transform>(bodies_->player).position);
  core::logDebug("[port:field] initializeLoadedMap (main.c:3803): the partner back at its saved "
                 "spot ({:.0f}, {:.0f})",
                 spot.position.x, spot.position.z);
  return true;
}

bool PartnerPlacement::placeOffScreen() {
  // map.c: getClosestTileOffScreen: a line of cells from the player's toward the partner's, one
  // step along the longer axis and the shorter one's share carried in an accumulator; the first
  // cell off screen. The engine also wants it free, in a clear line from the player and a cell
  // nearer than the partner already is.
  entt::registry& registry = bodies_->world->registry();
  const glm::vec3 player = registry.get<Transform>(bodies_->player).position;
  const glm::vec3 partner = registry.get<Transform>(bodies_->partner).position;
  const float nearer = groundDistance(partner, player) - assets::CollisionCellSize;
  const assets::CollisionCell from = assets::originalCellAt(player);
  const assets::CollisionCell to = assets::originalCellAt(partner);
  const auto& offScreenTest = field_->actors().partner().cues().offScreen();
  const std::optional<assets::CollisionCell> offScreen =
      walkCellLine(from, to, [&offScreenTest](assets::CollisionCell cell) {
        return offScreenTest(assets::collisionCellCenter(cell));
      });
  if (!offScreen) {
    return false;
  }
  const float radius = bodies_->rules.partner.mover.radius;
  const assets::CollisionCell cell = *offScreen;
  const glm::vec3 centre = assets::collisionCellCenter(cell);
  if (groundDistance(centre, player) > nearer ||
      !fitsOnGrid(field_->terrain().collision(), centre, radius) ||
      !isLineClear(field_->terrain().collision(), player, centre, 0.0F)) {
    return false;
  }
  glm::vec3 chosen = centre;
  chosen.y = player.y;
  scene::place(registry.get<Transform>(bodies_->partner), chosen,
               assets::yawOfDirection(player - chosen));
  registry.get<AnimationIntent>(bodies_->partner) = {};
  settle(player);
  ++teleports_;
  core::logDebug("[port:field] getClosestTileOffScreen (map.c): the partner, too far, comes back "
                 "from cell ({}, {}), {:.0f} from the player",
                 cell.column, cell.row, groundDistance(chosen, player));
  return true;
}

void PartnerPlacement::placeNearPlayer() {
  entt::registry& registry = bodies_->world->registry();
  const auto& player = registry.get<Transform>(bodies_->player);
  const float radius = bodies_->rules.partner.mover.radius;
  std::vector<glm::vec3> candidates{
      player.position - (assets::forwardOfYaw(player.yaw) * bodies_->rules.partner.spawnDistance)};
  for (const CollisionCell cell :
       std::views::reverse(field_->actors().partner().follow().trail().cells())) {
    candidates.push_back(assets::collisionCellCenter(cell));
  }
  candidates.push_back(assets::collisionCellCenter(field_->actors().host().lastCell()));
  for (const auto& [dx, dz] : GridNeighbours) {
    const glm::vec3 offset{static_cast<float>(dx), 0.0F, static_cast<float>(dz)};
    candidates.push_back(player.position + (offset * bodies_->rules.partner.spawnDistance));
  }
  glm::vec3 chosen = player.position;
  const auto clearOfOthers = [&](glm::vec3 candidate) {
    return clearForPartner(*field_, {.centre = ground(candidate), .half = radius}, PlayerWho);
  };
  for (const glm::vec3 candidate : candidates) {
    if (fitsOnGrid(field_->terrain().collision(), candidate, radius) &&
        isLineClear(field_->terrain().collision(), player.position, candidate, 0.0F) &&
        clearOfOthers(candidate)) {
      chosen = candidate;
      break;
    }
  }
  chosen.y = player.position.y;
  scene::place(registry.get<Transform>(bodies_->partner), chosen,
               assets::yawOfDirection(player.position - chosen));
  registry.get<AnimationIntent>(bodies_->partner) = {};
  settle(player.position);
  ++teleports_;
}

void PartnerPlacement::startBattleTrail(glm::vec3 partner) {
  field_->actors().partner().follow().trail().startBattle(originalPointOf(partner));
  battleTrail_ = true;
}

void PartnerPlacement::tickBattleTrail(glm::vec3 partner) {
  const glm::vec3 player = bodies_->world->registry().get<Transform>(bodies_->player).position;
  field_->actors().partner().follow().trail().tickBattle(
      field_->terrain().collision(), originalPointOf(player), originalPointOf(partner));
}

} // namespace dwe::game::field
