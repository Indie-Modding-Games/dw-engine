#include "field/battle/BattleSpace.hpp"

#include <glm/ext/vector_float3.hpp>

#include <cmath>
#include <numbers>

#include "field/actors/ActorPoses.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/battle/BattleVisuals.hpp"

namespace dwe::app {

namespace {

constexpr std::uint32_t RingNode = 1;

} // namespace

glm::vec3 flipToWorld(glm::vec3 original) {
  return {original.x, -original.y, -original.z};
}

glm::vec3 effectToWorld(const game::battle::EffectVector& v) {
  return {static_cast<float>(v.x), static_cast<float>(-v.y), static_cast<float>(-v.z)};
}

glm::vec3 statusVector(const game::battle::StatusVisuals::Vec3& v) {
  return {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
}

float sineRadiansOf(float angle) {
  constexpr float SineTurn = 512.0F;
  return angle * 2.0F * std::numbers::pi_v<float> / SineTurn;
}

float frameLerp(float from, float to, float frames, float frame) {
  return from + ((to - from) * frame / frames);
}

glm::mat4 worldAxes(const ConsoleMatrix& m) {
  constexpr std::array<float, 3> Flip{1.0F, -1.0F, -1.0F};
  glm::mat4 out{1.0F};
  for (std::size_t row = 0; row < 3; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      // glm is column-major: out[column][row].
      out[static_cast<glm::length_t>(column)][static_cast<glm::length_t>(row)] =
          Flip.at(row) * Flip.at(column) * m.at(row).at(column);
    }
  }
  return out;
}

ConsoleMatrix rotationAbout(float angle, int axis) {
  constexpr float Turn = 4096.0F;
  const float radians = angle * 2.0F * std::numbers::pi_v<float> / Turn;
  const float s = std::sin(radians);
  const float c = std::cos(radians);
  if (axis == 0) {
    return {{{1, 0, 0}, {0, c, -s}, {0, s, c}}};
  }
  if (axis == 1) {
    return {{{c, 0, s}, {0, 1, 0}, {-s, 0, c}}};
  }
  return {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};
}

ConsoleMatrix matrixProduct(const ConsoleMatrix& a, const ConsoleMatrix& b) {
  ConsoleMatrix out{};
  for (std::size_t row = 0; row < 3; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      for (std::size_t k = 0; k < 3; ++k) {
        out.at(row).at(column) += a.at(row).at(k) * b.at(k).at(column);
      }
    }
  }
  return out;
}

std::optional<glm::vec3> ringNodePoint(const FieldCast& cast, const ActorPoses& poses,
                                       const BattleVisualsState& visuals, std::size_t fighter) {
  const FieldActor* actor = fighter < visuals.statusBodies.size()
                                ? cast.fighterActor(visuals.statusBodies[fighter].npc)
                                : nullptr;
  return actor != nullptr ? poses.nodePoint(*actor, RingNode, glm::vec3{0.0F}) : std::nullopt;
}

} // namespace dwe::app
