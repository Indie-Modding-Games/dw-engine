#pragma once

#include <glm/vec2.hpp>

namespace dwe::app {

// drop_shadow.c: renderDropShadow: ETCDAT/SPOT256.TIM, uv 0x40, 0x80, 63 x 63, the image both the
// characters' and the ground items' shadows use.
inline constexpr glm::vec2 ShadowTexel{64.0F, 0.0F};
inline constexpr glm::vec2 ShadowTexels{63.0F, 63.0F};

} // namespace dwe::app
