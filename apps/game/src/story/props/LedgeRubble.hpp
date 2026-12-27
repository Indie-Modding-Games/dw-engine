#pragma once

#include <CoreMath.hpp>
#include <RulesetRandom.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dwe::app {

struct LedgeStone {
  glm::vec3 place{0.0F};
  glm::vec3 speed{0.0F};
  // Radians, about an axis of its own.
  float turn = 0.0F;
  float spin = 0.0F;
  glm::vec3 axis{0.0F, 1.0F, 0.0F};
  // World units from its middle to its side.
  float size = 0.0F;
};

struct LedgeDust {
  glm::vec3 place{0.0F};
  float size = 1.0F;
};

// The stones and the dust of the ledge that falls (LedgeFall), by real time.
class LedgeRubble {
public:
  explicit LedgeRubble(std::uint64_t seed) : random_(seed) {}

  // Stones that go under `floor` are gone.
  void clear(float floor);
  void advance(float seconds);
  // Throws stones from these places, up to `up` world units a second high.
  void throwStones(std::span<const glm::vec3> from, int count, float up);
  void puff(glm::vec3 at, float spread, float size);
  // From low to high.
  float roll(float low, float high);
  // One of so many.
  std::size_t pick(std::size_t count);

  [[nodiscard]] const std::vector<LedgeStone>& stones() const { return stones_; }
  // The dust that rose since the last time it was taken.
  [[nodiscard]] std::vector<LedgeDust> takeDust();

private:
  ruleset::Random random_;
  float floor_ = 0.0F;
  std::vector<LedgeStone> stones_;
  std::vector<LedgeDust> dust_;
};

} // namespace dwe::app
