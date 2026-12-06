#include <CoreLog.hpp>
#include <GymFieldActors.hpp>
#include <MapDocument.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace dwe::session {

namespace {

using game::gym::Actor;
using game::gym::Point;

std::string_view nameOf(Actor actor) {
  return actor == Actor::Tamer ? "player" : "partner";
}

std::size_t indexOf(Actor actor) {
  return actor == Actor::Tamer ? 0 : 1;
}

scene::Entity entityOf(const game::field::Field& field, Actor actor) {
  return actor == Actor::Tamer ? field.actors().host().entity() : field.actors().partner().entity();
}

glm::vec3 positionOf(const game::field::Field& field, Actor actor) {
  return actor == Actor::Tamer ? field.actors().host().state().position
                               : field.actors().partner().state().position;
}

// NPC_ENTITIES[0]: the script id of the map's first character record.
std::optional<std::int32_t> teacherId(const game::field::Field& field) {
  const assets::MapNpc* record = field.npcs().roster().record(0);
  return record != nullptr ? std::optional{record->scriptId} : std::nullopt;
}

// overworld.c: setActiveAnim, as the story animates an NPC: 0 hands it back to its own motion.
void animateTeacher(game::field::Field& field, std::int32_t animation) {
  const auto id = teacherId(field);
  const auto entity = gymEntityOf(field, Actor::Teacher);
  if (!id || !entity || !field.npcs().scripts().setScriptedAnimation(*id, animation)) {
    return;
  }
  if (animation == 0) {
    field.stage().script().releaseClip(*entity);
  } else {
    field.stage().script().animate(*entity, static_cast<std::uint32_t>(animation));
  }
}

} // namespace

Point gymSpotOffset(std::uint8_t spot) {
  constexpr std::int32_t Step = 260;
  constexpr std::array<Point, 4> Offsets{Point{.x = 0, .z = 0}, Point{.x = Step, .z = 0},
                                         Point{.x = -Step, .z = 0}, Point{.x = 0, .z = Step}};
  return spot < Offsets.size() ? Offsets.at(spot) : Point{};
}

void GymFieldActors::setSpot(std::uint8_t spot) {
  offset_ = gymSpotOffset(spot);
}

glm::vec3 gymWorldOf(Point spot, float height) {
  glm::vec3 world = assets::toWorldPosition({spot.x, 0, spot.z});
  world.y = height;
  return world;
}

void GymFieldActors::setTraining(bool training) {
  // The player's state 8 and partner.c: partnerSetState(10): both stand for the course. A course
  // the console starts finds the field free and holds it itself.
  game::field::Field& field = this->field();
  // In co-op the world's clock runs on while the course holds its player
  // (apps/docs/architecture/coop-training.md); alone, the field's hold stops it as before.
  session().world().lead().holdForCourse(training);
  if (training) {
    ownHold_ = !field.stage().holds().heldByScript();
    field.stage().holds().holdForScript(true);
    return;
  }
  for (const Actor actor : std::array{Actor::Tamer, Actor::Partner}) {
    field.stage().script().drive(entityOf(field, actor), {});
    field.stage().script().releaseClip(entityOf(field, actor));
  }
  walks_ = {};
  clips_ = {};
  if (std::exchange(ownHold_, false)) {
    field.stage().holds().holdForScript(false);
  }
}

void GymFieldActors::animate(Actor actor, std::int32_t animation) {
  if (animation < 0) {
    return;
  }
  if (actor == Actor::Teacher) {
    animateTeacher(field(), animation);
    return;
  }
  clips_.at(indexOf(actor)) = static_cast<std::uint32_t>(animation);
  field().stage().script().animate(entityOf(field(), actor), static_cast<std::uint32_t>(animation));
}

void GymFieldActors::holdInPlace(Actor actor, bool held) {
  if (const std::optional<scene::Entity> entity = gymEntityOf(field(), actor)) {
    field().stage().script().holdClipInPlace(*entity, held);
  }
}

void GymFieldActors::face(Actor actor, std::int32_t angle) {
  if (actor != Actor::Teacher) {
    field().stage().script().turn(entityOf(field(), actor), assets::yawFromOriginal(angle));
  }
}

void GymFieldActors::lookAt(Actor actor, Actor target) {
  // map.c: entityLookAtLocation.
  const std::optional<scene::Entity> entity = gymEntityOf(field(), actor);
  const std::optional<glm::vec3> from = gymPositionOf(field(), actor);
  const std::optional<glm::vec3> to = gymPositionOf(field(), target);
  if (!entity || !from || !to) {
    return;
  }
  glm::vec3 toward = *to - *from;
  toward.y = 0.0F;
  if (toward.x != 0.0F || toward.z != 0.0F) {
    field().stage().script().turn(*entity, assets::yawOfDirection(toward));
  }
}

void GymFieldActors::faceEachOther() {
  // map.c: entityLookAtLocation, both ways.
  game::field::Field& field = this->field();
  const glm::vec3 toPartner =
      field.actors().partner().state().position - field.actors().host().state().position;
  if (toPartner.x != 0.0F || toPartner.z != 0.0F) {
    field.stage().script().turn(field.actors().host().entity(), assets::yawOfDirection(toPartner));
    field.stage().script().turn(field.actors().partner().entity(),
                                assets::yawOfDirection(-toPartner));
  }
}

bool GymFieldActors::walk(Actor actor, std::optional<Point> spot) {
  // The original's tickEntityWalkTo faces the target every frame and walks at the walk clip's
  // speed; it ends on the spot's cell, or, walking back, on touching the player.
  game::field::Field& field = this->field();
  const scene::Entity entity = entityOf(field, actor);
  const glm::vec3 position = positionOf(field, actor);
  const bool toPlayer = !spot.has_value();
  if (spot && actor == Actor::Partner) {
    spot->x += offset_.x;
    spot->z += offset_.z;
  }
  const glm::vec3 target =
      toPlayer ? field.actors().host().state().position : gymWorldOf(*spot, position.y);
  glm::vec3 toward = target - position;
  toward.y = 0.0F;
  const float distance = glm::length(toward);
  const game::field::FieldRules& rules = field.rules();
  const float touch = rules.player.radius + rules.partner.mover.radius;
  const bool there = toPlayer
                         ? distance <= touch
                         : assets::collisionCellAt(position) == assets::collisionCellAt(target);
  if (there) {
    field.stage().script().drive(entity, {});
    walks_.at(indexOf(actor)) = false;
    return true;
  }
  if (!std::exchange(walks_.at(indexOf(actor)), true)) {
    core::logDebug("[port:gym] tickEntityWalkTo({}, {:.0f}, {:.0f})", nameOf(actor), target.x,
                   target.z);
  }
  const float yaw = assets::yawOfDirection(toward);
  field.stage().script().turn(entity, yaw);
  field.stage().script().drive(entity, assets::forwardOfYaw(yaw) * walkSpeed(actor));
  return false;
}

std::optional<scene::Entity> gymEntityOf(const game::field::Field& field, Actor actor) {
  if (actor != Actor::Teacher) {
    return entityOf(field, actor);
  }
  const auto id = teacherId(field);
  return id ? field.npcs().roster().entityOf(*id) : std::nullopt;
}

std::optional<glm::vec3> gymPositionOf(const game::field::Field& field, Actor actor) {
  if (actor != Actor::Teacher) {
    return positionOf(field, actor);
  }
  const auto id = teacherId(field);
  return id ? field.npcs().roster().positionOf(*id) : std::nullopt;
}

float GymFieldActors::walkSpeed(Actor actor) const {
  const game::field::FieldRules& rules = field().rules();
  const float fallback =
      actor == Actor::Tamer ? rules.player.walkSpeed : rules.partner.mover.walkSpeed;
  const std::optional<std::uint32_t> clip = clips_.at(indexOf(actor));
  const float speed = clip ? clipGroundSpeed(entityOf(field(), actor), *clip) : 0.0F;
  return speed > 0.0F ? speed : fallback;
}

} // namespace dwe::session
