#pragma once

#include <array>
#include <cstdint>

namespace dwe::game::field {

// map.c: COLLISION_GRACE_ROTATION: the cardinal rotations collisionGrace tries, by the eighth of a
// turn the character faces (rotation / 512), in the original's units.
inline constexpr std::array<std::array<std::int32_t, 4>, 8> GraceRotations{
    {{0x000, 0x400, 0xC00, 0x800},
     {0x400, 0x000, 0x800, 0xC00},
     {0x400, 0x800, 0x000, 0xC00},
     {0x800, 0x400, 0xC00, 0x000},
     {0x800, 0xC00, 0x400, 0x000},
     {0xC00, 0x800, 0x000, 0x400},
     {0xC00, 0x000, 0x800, 0x400},
     {0x000, 0xC00, 0x400, 0x800}}};
// map.c: collisionGrace turns at most 0x50 a frame toward the free side, and 32 with none free.
inline constexpr std::int32_t GraceTurn = 0x50;
inline constexpr std::int32_t StuckTurn = 32;

} // namespace dwe::game::field
