#pragma once

#include <cstdint>

#include "core/battle_context.hpp"

// The original's angles: 4096 units a turn, 0 facing its +Z (world -Z), growing toward +X.
namespace dwe::game::battle {

inline constexpr std::int32_t AngleUnitsPerTurn = 4096;
inline constexpr std::int32_t QuarterTurn = AngleUnitsPerTurn / 4;
inline constexpr std::int32_t HalfTurn = AngleUnitsPerTurn / 2;
inline constexpr std::int32_t AngleMask = AngleUnitsPerTurn - 1;
inline constexpr double Tau = 6.283185307179586;

double sineOf(double x);
double cosineOf(double x);
std::int32_t wrapAngle(std::int32_t angle);
// The facing of an angle (forward is (sin, cos) in the original's axes, (sin, -cos) in world axes).
Facing facingOf(std::int32_t angle);
// The angle of a facing (map.c: entityLookAtLocation's _atan).
std::int32_t angleOf(Facing facing);
// Turns from `from` toward `to` by at most `limit`, the shorter way (counterclockwise on a tie).
std::int32_t turnToward(std::int32_t from, std::int32_t to, std::int32_t limit);
// The angle from `from` toward `to` (math.c: _atan, as entityLookAtLocation calls it).
std::int32_t angleToward(Point from, Point to);
std::int64_t floorUnits(std::int64_t parts);
Point stepFrom(Point point, Facing facing, std::int32_t step);

} // namespace dwe::game::battle
