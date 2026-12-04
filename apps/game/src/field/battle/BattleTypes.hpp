#pragma once

#include <dwe/render/model_renderer.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace dwe::app {

// The effects' textures (by move and palette) and models.
struct EffectModelEntry {
  render::ModelHandle handle;
  std::size_t joints = 0;
};
// A fighter as its status visuals see it: its actor (none for the partner) and its species'
// height and radius (the species table).
struct StatusBody {
  std::optional<std::int32_t> npc;
  std::int32_t height = 0;
  std::int32_t radius = 0;
  // CONDITION_FX_OFFSETS of its species: the model node and the offset from it (original axes)
  // the poison and the confusion hang from; nothing for a species without one.
  std::optional<std::pair<std::uint32_t, glm::vec3>> conditionFx;
};
// Where a fighter's status visuals hang: its actor's position (world axes), the point of its
// species' CONDITION_FX_OFFSETS (translateConditionFXToEntity; the top of the body without one)
// and its body.
struct StatusAnchor {
  glm::vec3 feet{0.0F};
  glm::vec3 condition{0.0F};
  StatusBody body;
};
// A flattened fighter's shot in flight (game::battle::FlattenedShot) and its sprite: where it is
// on the battle's ground (the world's x and z), its height over the ground, the way it flies (a
// unit vector on the ground) and the first texel column of its sprite in DEFEFF's strip
// (data/battle's flattened_shots, before BTL_renderAuraProjectile's 0x60).
struct ShotSprite {
  std::size_t attacker = 0;
  glm::vec2 at{0.0F};
  float height = 0.0F;
  glm::vec2 facing{0.0F, 1.0F};
  std::int32_t column = 0;
};

} // namespace dwe::app
