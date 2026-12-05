#pragma once

#include <FieldNpcs.hpp>
#include <SceneWorld.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace dwe::game::field {

class Field;

inline constexpr std::int64_t PlayerWho = 0;
inline constexpr std::int64_t PartnerWho = 1;
inline constexpr std::int64_t FirstNpcWho = 2;

// A character's body for the release rule and the overlap watch.
struct Body {
  scene::Entity entity{};
  float half = 0.0F;
  // 0 the player, 1 the partner, an NPC's script id + 2 otherwise.
  std::int64_t who = 0;
};

// The player, the partner and the map's NPCs.
[[nodiscard]] std::vector<Body> bodiesOf(const Field& field);
[[nodiscard]] std::string nameOf(const Body& body);
[[nodiscard]] GroundSquare squareOf(const Field& field, const Body& body);
[[nodiscard]] bool inWall(const Field& field, glm::vec3 position);
// Whether a body clear of everyone but the player could stand on `there` (a partner's place).
[[nodiscard]] bool clearForPartner(const Field& field, const GroundSquare& there,
                                   std::int64_t firstCounted);

} // namespace dwe::game::field
