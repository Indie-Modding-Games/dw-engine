#pragma once

#include <Tournament.hpp>

#include <cstdint>

#include "show/ShowTypes.hpp"

namespace dwe::game::tournament::show {

inline constexpr std::int32_t One = 4096;
inline constexpr std::int32_t AngleMask = 0xfff;

// vecmath.c: getDistance on the ground (SquareRoot0, rounded down).
[[nodiscard]] std::int32_t groundDistance(std::int64_t dx, std::int64_t dz);

// A fighter's nodes without its drawn pose: its feet and half its height.
[[nodiscard]] ShowBones defaultBones(ArenaPoint at, ShowBody body);

// STD_setViewpointFromBone with no offset: the camera hangs on node 0 at the height of node 1 and
// stands `distance` away along the angles; the projection is 0x15e.
[[nodiscard]] ShowView viewFromBone(const ShowBones& bones, std::int32_t pitch, std::int32_t yaw,
                                    std::int32_t distance);

} // namespace dwe::game::tournament::show
