#pragma once

#include <FieldRules.hpp>
#include <SceneWorld.hpp>

namespace dwe::game::field {

// What every part of the field works on: the scene world, the bodies of the player and the partner
// in it, and the rules.
struct FieldBodies {
  scene::World* world = nullptr;
  FieldRules rules;
  scene::Entity player{};
  scene::Entity partner{};
};

} // namespace dwe::game::field
