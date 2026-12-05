#include <ActorSpacing.hpp>
#include <ClipMotion.hpp>
#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldGrid.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

#include "motion/Bodies.hpp"
#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

using scene::Transform;

// The part of two squares' summed half sides they must overlap by, on both axes, to stand in
// each other.
constexpr float DeepOverlap = 0.5F;
// The release rule's search: rings this far apart around where the character stood, out to this
// many (six cells).
constexpr float SpotStep = 25.0F;
constexpr int SpotRings = 24;

bool freeFor(const Field& field, const Body& self, glm::vec3 at, std::span<const Body> others) {
  if (!fitsOnGrid(field.terrain().collision(), at, self.half) ||
      field.triggers().warpsOn(
          field.terrain().collision().trigger(assets::collisionCellAt(at)).value_or(0))) {
    return false;
  }
  const GroundSquare square{.centre = ground(at), .half = self.half};
  return std::ranges::none_of(others, [&](const Body& other) {
    return other.entity != self.entity && squaresOverlap(square, squareOf(field, other));
  });
}

std::optional<glm::vec3> freeSpotNear(const Field& field, const Body& self, glm::vec3 from,
                                      glm::vec2 away, bool walled, std::span<const Body> others) {
  const float base = glm::length(away) > 0.0F ? std::atan2(away.y, away.x) : 0.0F;
  for (int ring = 1; ring <= SpotRings; ++ring) {
    const float distance = SpotStep * static_cast<float>(ring);
    const int count = std::max(8, static_cast<int>(std::ceil(Turn * distance / SpotStep)));
    // The spots straight away from what it stands in first, then alternately to either side.
    for (int index = 0; index < count; ++index) {
      const int side = (index + 1) / 2;
      const float angle = base + (static_cast<float>(index % 2 == 0 ? side : -side) * Turn /
                                  static_cast<float>(count));
      const glm::vec3 spot = from + (glm::vec3{std::cos(angle), 0.0F, std::sin(angle)} * distance);
      // Out of a wall it may cross the wall's cells; otherwise it does not go through a wall.
      if (freeFor(field, self, spot, others) &&
          (walled || isLineClear(field.terrain().collision(), from, spot, 0.0F))) {
        return spot;
      }
    }
  }
  return std::nullopt;
}

} // namespace

bool bodiesOverlap(const GroundSquare& a, const GroundSquare& b) {
  return squaresOverlap(a, b, (a.half + b.half) * DeepOverlap);
}

ActorSpacing::ActorSpacing(Field& field, FieldBodies& bodies) : field_(&field), bodies_(&bodies) {}

void ActorSpacing::separateDue() {
  if (due_ && (!field_->actors().partner().placement().makesRoom() || yields_)) {
    separate(*std::exchange(due_, std::nullopt));
  }
}

bool ActorSpacing::scriptWalkBumps(scene::Entity walker) const {
  const std::vector<Body> all = bodiesOf(*field_);
  const auto self = std::ranges::find(all, walker, &Body::entity);
  if (self == all.end()) {
    return false;
  }
  const glm::vec2 step = field_->stage().script().clipMomentum(walker);
  GroundSquare moved = squareOf(*field_, *self);
  moved.centre += step;
  // map.c: entityCheckEntityCollision: the player's whole square on the field (GAME_STATE 0).
  const bool player = self->who == PlayerWho;
  return std::ranges::any_of(all, [&](const Body& other) {
    if (other.entity == walker) {
      return false;
    }
    const GroundSquare square = squareOf(*field_, other);
    return player ? squaresOverlap(moved, square) : leadingEdgesTouch(moved, step, square);
  });
}

void ActorSpacing::setPartnerRadius(float radius) {
  if (radius <= 0.0F || radius == bodies_->rules.partner.mover.radius) {
    return;
  }
  core::logDebug("[positions] the partner's radius {:.0f} -> {:.0f} (its species')",
                 bodies_->rules.partner.mover.radius, radius);
  bodies_->rules.partner.mover.radius = radius;
  field_->actors().partner().follow().setRadius(static_cast<std::int32_t>(std::lround(radius)));
  requestSeparation("partner size");
}

void ActorSpacing::releaseHandoff(std::string_view why) {
  // Where the partner followed the player before the hold says nothing now: the trail, the stuck
  // time and the player's last cell start over, as on entering a map. A battle keeps the trail its
  // partner left (battle_main.c: BTL_tickPartnerWaypointTrail), which the partner walks back.
  const glm::vec3 player = bodies_->world->registry().get<Transform>(bodies_->player).position;
  if (!std::exchange(field_->actors().partner().placement().battleTrail(), false)) {
    field_->actors().partner().follow().trail().forget(originalPointOf(player));
  }
  field_->actors().partner().placement().stuckSeconds() = 0.0F;
  field_->actors().host().lastCell() = assets::collisionCellAt(player);
  requestSeparation(why);
}

void ActorSpacing::placeAt(scene::Entity entity, glm::vec3 position, float yaw) {
  // model.c: setEntityPosition: the location and the animation's own copy of it (here the
  // interpolation's previous pose) both jump there.
  scene::place(bodies_->world->registry().get<Transform>(entity), position, yaw);
  releaseHandoff("place");
  // The place is exact: a comparison with the original starts from it, and the original moves
  // nobody off where its trace starts.
  due_.reset();
  field_->actors().partner().placement().makesRoom() = false;
}

void ActorSpacing::requestSeparation(std::string_view why) {
  if (!due_) {
    due_ = std::string{why};
  } else if (!due_->contains(why)) {
    due_->append(", ").append(why);
  }
}

void ActorSpacing::placePlayerWithPartner(assets::SpawnPoint spot) {
  placeAt(bodies_->player, spot.position, spot.yaw);
  field_->actors().host().lastCell() = assets::collisionCellAt(spot.position);
  field_->actors().host().trail().enter(field_->actors().host().lastCell());
  field_->triggers().rememberCell(spot.position);
  field_->actors().partner().follow().trail().forget(originalPointOf(spot.position));
  if (!field_->stage().script().clipOf(bodies_->partner)) {
    field_->actors().partner().placement().placeNearPlayer();
  }
}

assets::SpawnPoint ActorSpacing::spotBeside(assets::SpawnPoint at) const {
  // Its own partner comes along after it (placePartnerNearPlayer), so it takes no spot.
  std::vector<Body> others = bodiesOf(*field_);
  std::erase_if(others, [](const Body& body) { return body.who == PartnerWho; });
  for (const GuestPlayer& player : field_->actors().guests().players()) {
    others.push_back({.entity = player.entity, .half = bodies_->rules.player.radius, .who = -1});
    if (player.partner) {
      others.push_back(
          {.entity = player.partner->entity, .half = player.partner->radius, .who = -1});
    }
  }
  const Body self = others.front();
  const glm::vec3 forward = assets::forwardOfYaw(at.yaw);
  const glm::vec3 side{-forward.z, 0.0F, forward.x};
  const std::array<glm::vec3, 8> directions{side,
                                            -side,
                                            -forward,
                                            forward,
                                            glm::normalize(side - forward),
                                            glm::normalize(-side - forward),
                                            glm::normalize(side + forward),
                                            glm::normalize(-side + forward)};
  const float spacing = (bodies_->rules.player.radius * 2.0F) + SpotStep;
  for (int ring = 1; ring <= SpotRings; ++ring) {
    const float distance = spacing + (SpotStep * static_cast<float>(ring - 1));
    for (const glm::vec3 direction : directions) {
      const glm::vec3 spot = at.position + (direction * distance);
      if (freeFor(*field_, self, spot, others) &&
          isLineClear(field_->terrain().collision(), at.position, spot, 0.0F)) {
        return {.position = spot, .yaw = assets::yawOfDirection(at.position - spot)};
      }
    }
  }
  return at;
}

std::int32_t ActorSpacing::separate(std::string_view why) {
  entt::registry& registry = bodies_->world->registry();
  const std::vector<Body> all = bodiesOf(*field_);
  std::int32_t moved = 0;
  for (std::size_t index = 0; index < all.size(); ++index) {
    const Body& body = all[index];
    // An NPC stays where the map, its path or a script put it, even on a wall cell or in someone:
    // the original never moves an NPC it does not walk (measured: Kunemon on its bed in mayo02
    // keeps (143, -1000) through a talk and 300 frames after; room02's Agumon stands behind the
    // counter, on wall cells too). The others step around it.
    if (body.who >= FirstNpcWho) {
      continue;
    }
    auto& transform = registry.get<Transform>(body.entity);
    const bool walled = inWall(*field_, transform.position);
    // The player gives way to nobody, but to an NPC right after a load (yieldPlayerToNpcsOnLoad);
    // the partner to everybody.
    std::optional<std::size_t> under;
    const bool yields = body.who == PartnerWho || (body.who == PlayerWho && yields_);
    for (std::size_t other = 0; yields && other < all.size() && !under; ++other) {
      const bool counts = body.who == PartnerWho || all[other].who >= FirstNpcWho;
      if (other != index && counts &&
          bodiesOverlap(squareOf(*field_, body), squareOf(*field_, all[other]))) {
        under = other;
      }
    }
    if (!walled && !under) {
      continue;
    }
    const std::string reason = walled ? std::string{"in a wall"} : nameOf(all[*under]);
    const glm::vec2 away = under
                               ? ground(transform.position) - squareOf(*field_, all[*under]).centre
                               : glm::vec2{0.0F};
    const std::optional<glm::vec3> spot =
        freeSpotNear(*field_, body, transform.position, away, walled, all);
    if (!spot) {
      core::logWarning("[positions] release ({}): no free spot near {} ({}); it stays", why,
                       nameOf(body), reason);
      continue;
    }
    core::logDebug("[positions] release ({}): {} from ({:.0f}, {:.0f}) to ({:.0f}, {:.0f}): {}",
                   why, nameOf(body), transform.position.x, transform.position.z, spot->x, spot->z,
                   reason);
    scene::place(transform, {spot->x, transform.position.y, spot->z}, transform.yaw);
    ++moved;
    if (body.who == PlayerWho) {
      field_->actors().host().lastCell() = assets::collisionCellAt(*spot);
      field_->triggers().rememberCell(*spot);
      field_->actors().host().walk().target().clear();
    } else {
      field_->actors().partner().placement().stuckSeconds() = 0.0F;
      field_->actors().partner().placement().makesRoom() = false;
      registry.get<scene::AnimationIntent>(bodies_->partner) = {};
    }
  }
  return moved;
}

} // namespace dwe::game::field
