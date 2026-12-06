#pragma once

#include <FieldRules.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

#include <glm/vec3.hpp>

namespace dwe::game::field {

// What every part of the field works on: the scene world, the bodies of the player and the partner
// in it, and the rules.
struct FieldBodies {
  scene::World* world = nullptr;
  FieldRules rules;
  scene::Entity player{};
  scene::Entity partner{};

  [[nodiscard]] glm::vec3 playerPosition() const {
    return world->registry().get<scene::Transform>(player).position;
  }
  [[nodiscard]] glm::vec3 partnerPosition() const {
    return world->registry().get<scene::Transform>(partner).position;
  }
};

} // namespace dwe::game::field
