#include <FieldInput.hpp>

namespace dwe::game::field {

CharacterState characterStateOf(const entt::registry& registry, scene::Entity entity) {
  const auto& transform = registry.get<scene::Transform>(entity);
  return {.position = transform.position,
          .yaw = transform.yaw,
          .motion = registry.get<scene::AnimationIntent>(entity).motion,
          .placements = transform.placements};
}

} // namespace dwe::game::field
