#include <map/InsectWander.hpp>
#include <map/MapLayeredPoints.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace dwe::render {

InsectChance::InsectChance(glm::vec2 at, std::int32_t index)
    : seed_{(static_cast<std::int64_t>((at.x * 7.0F) + (at.y * 4099.0F)) * 64) + index} {}

double InsectChance::pick(std::uint32_t which, std::int64_t round) const {
  return chanceOf(seed_, round, which);
}

glm::dvec2 InsectChance::place(std::uint32_t which, std::int64_t round) const {
  const double angle = pick(which, round) * 2.0 * std::numbers::pi;
  return glm::dvec2{std::cos(angle), std::sin(angle)} * std::sqrt(pick(which + 1, round));
}

InsectChance::Leg InsectChance::legAt(std::uint32_t which, double seconds, double length) const {
  // Less than one, so that no stretch ends before it starts.
  constexpr double Uneven = 0.7;
  const auto startOf = [&](std::int64_t number) {
    return (static_cast<double>(number) + (Uneven * (pick(which, number) - 0.5))) * length;
  };
  auto number = static_cast<std::int64_t>(std::floor(seconds / length));
  if (seconds < startOf(number)) {
    --number;
  } else if (seconds >= startOf(number + 1)) {
    ++number;
  }
  return {.number = number, .from = startOf(number), .until = startOf(number + 1)};
}

double InsectChance::noise(std::uint32_t which, double beats) const {
  const double whole = std::floor(beats);
  const auto beat = static_cast<std::int64_t>(whole);
  return (2.0 * std::lerp(pick(which, beat), pick(which, beat + 1), eased(beats - whole))) - 1.0;
}

glm::dvec2 InsectChance::wander(std::uint32_t which, double seconds, double length) const {
  const Leg leg = legAt(which, seconds, length);
  const double part = (seconds - leg.from) / (leg.until - leg.from);
  const glm::dvec2 before = place(which + 1, leg.number - 1);
  const glm::dvec2 from = place(which + 1, leg.number);
  const glm::dvec2 to = place(which + 1, leg.number + 1);
  const glm::dvec2 after = place(which + 1, leg.number + 2);
  // A curve through the places that takes each one going from the one before to the one after.
  constexpr double Bend = 0.4;
  const glm::dvec2 leaves = (to - before) * Bend;
  const glm::dvec2 arrives = (after - from) * Bend;
  const double square = part * part;
  const double cube = square * part;
  return (from * ((2.0 * cube) - (3.0 * square) + 1.0)) +
         (leaves * (cube - (2.0 * square) + part)) + (to * ((3.0 * square) - (2.0 * cube))) +
         (arrives * (cube - square));
}

double eased(double part) {
  const double within = std::clamp(part, 0.0, 1.0);
  return within * within * (3.0 - (2.0 * within));
}

} // namespace dwe::render
