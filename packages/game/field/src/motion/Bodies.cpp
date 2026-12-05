#include "motion/Bodies.hpp"

#include <ActorSpacing.hpp>
#include <Field.hpp>

#include <algorithm>
#include <format>

#include "motion/GroundMath.hpp"

namespace dwe::game::field {

std::vector<Body> bodiesOf(const Field& field) {
  const FieldBodies& bodies = field.bodies();
  std::vector<Body> all{
      {.entity = bodies.player, .half = bodies.rules.player.radius, .who = PlayerWho},
      {.entity = bodies.partner, .half = bodies.rules.partner.mover.radius, .who = PartnerWho},
  };
  for (const NpcBody& npc : field.npcs().roster().bodies()) {
    all.push_back({.entity = npc.entity, .half = npc.half, .who = npc.scriptId + FirstNpcWho});
  }
  return all;
}

std::string nameOf(const Body& body) {
  if (body.who == PlayerWho) {
    return "player";
  }
  if (body.who == PartnerWho) {
    return "partner";
  }
  return std::format("npc{}", body.who - FirstNpcWho);
}

GroundSquare squareOf(const Field& field, const Body& body) {
  return {.centre =
              ground(field.bodies().world->registry().get<scene::Transform>(body.entity).position),
          .half = body.half};
}

bool inWall(const Field& field, glm::vec3 position) {
  return field.terrain().collision().isBlocked(assets::collisionCellAt(position));
}

bool clearForPartner(const Field& field, const GroundSquare& there, std::int64_t firstCounted) {
  return std::ranges::none_of(bodiesOf(field), [&](const Body& body) {
    return body.who >= firstCounted && body.who != PartnerWho &&
           bodiesOverlap(there, squareOf(field, body));
  });
}

} // namespace dwe::game::field
