#pragma once

#include <CoreMath.hpp>
#include <SessionStoryProps.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "story/props/LedgeRubble.hpp"

namespace dwe::app {

// The parts the ledge breaks into, from the one the player stands on.
inline constexpr std::size_t LedgeParts = 3;

// Where the ledge is, in the world.
struct LedgePlace {
  // Under the middle of each part.
  std::array<glm::vec3, LedgeParts> parts{};
  // The line where it breaks off, and its rim over the canyon.
  std::array<glm::vec3, 4> crack{};
  std::array<glm::vec3, 4> rim{};
};

// How far a part has gone: world units down, radians clockwise and background pixels across.
struct LedgePartMove {
  float down = 0.0F;
  float turn = 0.0F;
  float across = 0.0F;
};

// Seconds since the moment began and since the crack, when in the moment the two land, and whether
// the ledge is in parts.
struct LedgeTimes {
  float moment = 0.0F;
  float crack = 0.0F;
  float lands = 0.0F;
  bool broken = false;
};

// The ledge of the Great Canyon that gives way under the player and the partner, by real time: it
// trembles, cracks, and falls in three parts, and the two land in dust on the floor below. Only
// what is seen: the story moves the two (session: routine 270).
class LedgeFall {
public:
  explicit LedgeFall(std::uint64_t seed) : rubble_(seed) {}

  void tremble(const LedgePlace& place);
  // The part the player stands on goes, and what is left of the ledge with it.
  void fall();
  // The two touch the ground at `feet` this many seconds from now.
  void land(float seconds, std::span<const glm::vec3> feet);
  void clear();

  void advance(float seconds);

  [[nodiscard]] bool active() const { return moment_.has_value(); }
  // Whether the ledge is in parts by now.
  [[nodiscard]] bool broken() const { return times_.broken; }
  [[nodiscard]] LedgePartMove part(std::size_t part) const;
  // Where the floor is, while the two come down to it.
  [[nodiscard]] std::optional<float> landingFloor() const;
  // How far the picture is moved, in background pixels.
  [[nodiscard]] glm::vec2 shake() const;
  [[nodiscard]] LedgeRubble& rubble() { return rubble_; }

private:
  void advanceTremble(float before);
  void advanceFall(float before);
  void advanceLanding(float before);

  LedgeRubble rubble_;
  std::optional<session::LedgeMoment> moment_;
  LedgePlace place_;
  std::vector<glm::vec3> feet_;
  LedgeTimes times_;
};

} // namespace dwe::app
