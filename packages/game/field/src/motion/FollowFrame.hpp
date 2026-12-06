#pragma once

#include <PartnerFollow.hpp>

#include <glm/vec3.hpp>

namespace dwe::game::field {

class Field;

// A follow frame toward the player at `playerPosition` for a partner of `radius` on the map, the
// NPCs blocking its steps, with the host partner's dice.
[[nodiscard]] PartnerFollow::Frame followFrame(const Field& field, glm::vec3 playerPosition,
                                               float height, float radius);

} // namespace dwe::game::field
