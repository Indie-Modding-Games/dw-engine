#include <Field.hpp>
#include <FieldCharacters.hpp>

namespace dwe::game::field {

using scene::Transform;

FieldCharacters::FieldCharacters(Field& field, FieldBodies& bodies)
    : bodies_(&bodies), host_(field, bodies), partner_(field, bodies), guests_(field, bodies),
      spacing_(field, bodies), timing_(field, bodies), care_(field, bodies) {}

bool FieldCharacters::partnerBeside() const {
  const entt::registry& registry = bodies_->world->registry();
  const glm::vec3 player = registry.get<Transform>(bodies_->player).position;
  const glm::vec3 partner = registry.get<Transform>(bodies_->partner).position;
  const float distance = glm::length(glm::vec2{player.x - partner.x, player.z - partner.z});
  return distance < bodies_->rules.partner.walkDistance * bodies_->rules.partner.mover.radius;
}

void FieldCharacters::playerFacePartner() {
  const glm::vec3 partner =
      bodies_->world->registry().get<Transform>(bodies_->partner).position;
  host_.turnTo(partner);
}

void FieldCharacters::faceEachOther() {
  entt::registry& registry = bodies_->world->registry();
  auto& partner = registry.get<Transform>(bodies_->partner);
  auto& player = registry.get<Transform>(bodies_->player);
  const glm::vec3 toPlayer = player.position - partner.position;
  if (toPlayer.x != 0.0F || toPlayer.z != 0.0F) {
    // At once (partner.c: entityLookAtLocation): nothing to draw between the old facings.
    partner.yaw = assets::yawOfDirection(toPlayer);
    player.yaw = assets::yawOfDirection(-toPlayer);
    partner.previousYaw = partner.yaw;
    player.previousYaw = player.yaw;
  }
}

} // namespace dwe::game::field
