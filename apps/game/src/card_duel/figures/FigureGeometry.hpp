#pragma once

#include <CardDuelFigures.hpp>
#include <CoreMath.hpp>

#include <span>

namespace dwe::app {

// The table's picture, which every number of duel/figures is counted in.
inline constexpr glm::vec2 TablePicture{1920.0F, 1080.0F};

// The part of the table's picture a figure is drawn in (left, top, right, bottom): its box with
// room for what it does, inside the picture.
[[nodiscard]] glm::vec4 figureRegion(const glm::vec4& box);

// The table's projection, cut to a region of its picture.
[[nodiscard]] glm::mat4 regionProjection(float fieldOfViewDegrees, const glm::vec4& region);

// Lays the table's space flat on the height `ground`, away from a light: a shadow's shape.
[[nodiscard]] glm::mat4 shadowOnGround(const glm::vec3& light, float ground);

// Left and right of what the points cover in the table's picture, and the lowest height among them.
struct FigureReach {
  float left = 0.0F;
  float right = 0.0F;
  float low = 0.0F;
};
[[nodiscard]] FigureReach reachOf(std::span<const glm::vec3> points, const glm::mat4& world,
                                  const game::card_duel::FigureTable& table);

// How far a figure has to move, in the table's space, so that it stays inside its region, as far as
// it was at rest, and never sinks into the table.
[[nodiscard]] glm::vec3 pushInside(const FigureReach& now, const FigureReach& rest,
                                   const glm::vec4& region,
                                   const game::card_duel::FigureTable& table, float depth);

} // namespace dwe::app
