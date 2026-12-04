// An engine addition: the original has no online play (apps/docs/architecture/multiplayer.md, §6
// decision 3).
#include "coop/battles/BattleFigures.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

#include "field/battle/FieldFighters.hpp"

namespace dwe::app {
namespace {

namespace coop = game::coop;

constexpr float FullTurn = 2.0F * std::numbers::pi_v<float>;
constexpr float YawSteps = 65536.0F;
constexpr float PaceSteps = 16.0F;

std::uint16_t yawOf(float radians) {
  float turn = std::fmod(radians, FullTurn);
  if (turn < 0.0F) {
    turn += FullTurn;
  }
  return static_cast<std::uint16_t>(
      static_cast<std::uint32_t>(std::lround(turn / FullTurn * YawSteps)) & 0xFFFFU);
}

float radiansOf(std::uint16_t yaw) {
  return static_cast<float>(yaw) / YawSteps * FullTurn;
}

} // namespace

coop::BattleFigure figureOf(const HeldFigure& held) {
  const FighterFigure& figure = held.figure;
  return {.slot = held.npc ? static_cast<std::int16_t>(*held.npc) : coop::PartnerFigureSlot,
          .x = static_cast<std::int32_t>(std::lround(figure.x)),
          .z = static_cast<std::int32_t>(std::lround(figure.z)),
          .yaw = yawOf(figure.yaw),
          .clip = static_cast<std::uint16_t>(figure.clip),
          .starts = figure.starts,
          .frozen = figure.frozen,
          .pace = static_cast<std::uint8_t>(
              std::clamp(std::lround(figure.pace * PaceSteps), 1L, 255L))};
}

FighterFigure fighterOf(const coop::BattleFigure& figure) {
  return {.x = static_cast<float>(figure.x),
          .z = static_cast<float>(figure.z),
          .yaw = radiansOf(figure.yaw),
          .clip = figure.clip,
          .starts = figure.starts,
          .frozen = figure.frozen,
          .pace = static_cast<float>(figure.pace) / PaceSteps};
}

} // namespace dwe::app
