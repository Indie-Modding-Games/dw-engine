#pragma once

#include <CoreMath.hpp>

#include <cstdint>

namespace dwe::render {

// What an insect chooses by chance: the same for the same insect at the same time.
class InsectChance {
public:
  InsectChance(glm::vec2 at, std::int32_t index);

  // One of the uneven stretches a time is cut into.
  struct Leg {
    std::int64_t number = 0;
    double from = 0.0;
    double until = 0.0;
  };
  // The stretch, about `length` long, that `seconds` falls in; `which` tells one use from another.
  [[nodiscard]] Leg legAt(std::uint32_t which, double seconds, double length) const;

  // 0 to 1, by stretch.
  [[nodiscard]] double pick(std::uint32_t which, std::int64_t round) const;
  // A place no farther than 1 from the middle, by stretch.
  [[nodiscard]] glm::dvec2 place(std::uint32_t which, std::int64_t round) const;
  // -1 to 1, gently; `beats` is the time in changes.
  [[nodiscard]] double noise(std::uint32_t which, double beats) const;
  // Goes from place to place in curves, about `length` seconds each.
  [[nodiscard]] glm::dvec2 wander(std::uint32_t which, double seconds, double length) const;

private:
  std::int64_t seed_ = 0;
};

// 0 to 1, with an easy start and end.
[[nodiscard]] double eased(double part);

} // namespace dwe::render
