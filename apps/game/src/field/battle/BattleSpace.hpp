#pragma once

#include <dwe/game/battle/effect_runner.hpp>
#include <dwe/game/battle/status_visuals.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <optional>

namespace dwe::app {

struct FieldCast;
class ActorPoses;
struct BattleVisualsState;

// A point in the original's axes in the world's: y and z point the other way.
[[nodiscard]] glm::vec3 flipToWorld(glm::vec3 original);
// An effect's vector in the world's axes (core::fromOriginalAxes).
[[nodiscard]] glm::vec3 effectToWorld(const game::battle::EffectVector& v);
[[nodiscard]] glm::vec3 statusVector(const game::battle::StatusVisuals::Vec3& v);
using ConsoleMatrix = std::array<std::array<float, 3>, 3>;

// A console 3 x 3 matrix (already in units of one) as a world matrix: F M F, F = diag(1, -1, -1).
[[nodiscard]] glm::mat4 worldAxes(const ConsoleMatrix& m);
// RotMatrix's turn about one axis (0 x, 1 y, 2 z), 4096 a turn, in the console's axes.
[[nodiscard]] ConsoleMatrix rotationAbout(float angle, int axis);
[[nodiscard]] ConsoleMatrix matrixProduct(const ConsoleMatrix& a, const ConsoleMatrix& b);
// An angle of the original's sine table (512 to the turn) in radians.
[[nodiscard]] float sineRadiansOf(float angle);
// effect_common.c: lerp from `from` at frame 0 to `to` at `frames`.
[[nodiscard]] float frameLerp(float from, float to, float frames, float frame);
// BTL_renderBuffRings: the second node of the ringed fighter's actor, if it has one.
[[nodiscard]] std::optional<glm::vec3> ringNodePoint(const FieldCast& cast, const ActorPoses& poses,
                                                     const BattleVisualsState& visuals,
                                                     std::size_t fighter);

} // namespace dwe::app
