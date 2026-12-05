#include <CurlingRink.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

#include "kar_math.hpp"

// The racks, the obstacles and the rings (kar.c: KAR_setupMatch, KAR_checkStonesStopped,
// KAR_classifyStoneRings, KAR_updateRingMarkers).
namespace dwe::game::curling {

namespace {

using kar::distance;
using kar::roll;

// KAR_setupMatch: the obstacles' x (KAR_D_8005AB98) less rand() % 319, their z -(rand() % 1000 +
// 1000); the racks' stones at x -+700 and heights i * 170 - 80.
constexpr std::array<std::int32_t, 3> ObstacleX{0x2C1, 0xEB, -0xEB};
constexpr std::int32_t ObstacleSpread = 0x13F;
constexpr std::int32_t ObstacleDepth = 0x3E8;
constexpr std::int32_t ObstacleCount = 3;
constexpr std::int32_t RackX = 0x2BC;
constexpr std::int32_t RackStep = 0xAA;
constexpr std::int32_t RackBase = 0x50;
constexpr std::int32_t TypeRoll = 10;
constexpr std::int32_t LastType = 3;
// KAR_checkStonesStopped: a stone at rest this far up the rink is out.
constexpr std::int32_t OutLine = 0xBE;
// KAR_classifyStoneRings: only stones past this line count.
constexpr std::int32_t ScoreLine = -0x564;
constexpr std::size_t MarkedRings = 4;

struct Setup {
  const CurlingRules& rules;
  bool demonstration;
  std::int32_t obstacles;
  ruleset::Random& random;
};

// A rack's stone waits in it; the first `obstacles` obstacles go down the rink, the others out.
void placeStone(Stone& stone, std::size_t team, std::size_t index, const Setup& setup) {
  const auto i = static_cast<std::int32_t>(index);
  if (team < ObstacleTeam) {
    stone.height = (i * RackStep) - RackBase;
    stone.position = {.x = team != 0 ? RackX : -RackX, .z = 0};
    stone.state = stone_state::Waiting;
  } else if (i < setup.obstacles) {
    stone.height = 0;
    stone.position.x = ObstacleX.at(index) - roll(setup.random, ObstacleSpread);
    stone.position.z = -(roll(setup.random, ObstacleDepth) + ObstacleDepth);
    stone.state = stone_state::Sliding;
  } else {
    stone.height = 0;
    stone.position = {};
    stone.state = stone_state::Out;
  }
}

void setupStone(Stone& stone, std::size_t team, std::size_t index, const Setup& setup) {
  const std::int32_t pick = roll(setup.random, TypeRoll);
  stone.speed = 0;
  stone.angle = 0;
  stone.ring = 0;
  stone.previousRing = 0;
  stone.spin = 0;
  if (!setup.demonstration) {
    const auto& types = setup.rules.stoneTypes;
    stone.type = types.at(static_cast<std::size_t>(pick) % types.size());
  } else {
    stone.type = std::min(static_cast<std::int32_t>(index), LastType);
  }
  placeStone(stone, team, index, setup);
  stone.target = stone.position;
  stone.weight = setup.rules.weights.at(static_cast<std::size_t>(stone.type));
}

// Zeroes the speed of the team's stones at rest up to the first one still moving; whether one
// moves.
bool stopRestingStones(Team& team) {
  for (Stone& stone : team.stones) {
    if (stone.state <= 0) {
      continue;
    }
    if (stone.speed > 0) {
      return true;
    }
    stone.speed = 0;
  }
  return false;
}

bool inRing(const Stone& stone, const Ring& ring) {
  return distance(stone.position.x - ring.x, stone.position.z - ring.z) <= ring.radius;
}

// The bit of the first ring not lit in `lit` that a stone is over, 0 none.
std::uint32_t firstUnlitRing(const Stone& stone, std::span<const Ring> rings, std::uint32_t lit) {
  std::uint32_t bit = 1;
  for (const Ring& ring : rings) {
    if ((lit & bit) == 0 &&
        distance(stone.position.x - ring.x, stone.position.z - ring.z) < ring.radius) {
      return bit;
    }
    bit <<= 1U;
  }
  return 0;
}

} // namespace

void Rink::setup(bool demonstration, ruleset::Random& random) {
  const Setup setup{.rules = *rules_,
                    .demonstration = demonstration,
                    .obstacles = roll(random, ObstacleCount),
                    .random = random};
  for (std::size_t team = 0; team < Teams; ++team) {
    Team& line = teams_.at(team);
    static_cast<void>(random.next());
    line.score = 0;
    line.thrown = 0;
    line.plannedPower = 0;
    line.plannedStone = 0;
    for (std::size_t index = 0; index < StonesPerTeam; ++index) {
      setupStone(line.stones.at(index), team, index, setup);
    }
  }
}

bool Rink::settle() {
  bool moving = false;
  for (Team& team : teams_) {
    if (stopRestingStones(team)) {
      moving = true;
    }
  }
  for (Team& team : teams_) {
    for (Stone& stone : team.stones) {
      if (stone.state > 0 && stone.position.z >= OutLine && stone.speed <= 0) {
        stone.state = stone_state::Out;
      }
    }
  }
  return !moving;
}

void Rink::classifyRings() {
  for (std::size_t team = 0; team < ObstacleTeam; ++team) {
    Team& line = teams_.at(team);
    line.score = 0;
    for (Stone& stone : line.stones) {
      stone.previousRing = stone.ring;
      stone.ring = 0;
      if (stone.state <= 0 || stone.position.z >= ScoreLine) {
        continue;
      }
      const auto zone = std::ranges::find_if(
          rules_->rings, [&stone](const Ring& ring) { return inRing(stone, ring); });
      if (zone != rules_->rings.end()) {
        const auto number = static_cast<std::int32_t>(zone - rules_->rings.begin()) + 1;
        stone.ring = team != 0 ? number | ring_code::Opponent : number;
      }
    }
  }
}

std::uint32_t Rink::ringsUnderSlidingStones() const {
  const auto rings = std::span{rules_->rings}.first(static_cast<std::size_t>(markedRings()));
  std::uint32_t lit = 0;
  for (std::size_t team = 0; team < ObstacleTeam; ++team) {
    for (const Stone& stone : teams_.at(team).stones) {
      if (stone.state > 0 && stone.speed > 0) {
        lit |= firstUnlitRing(stone, rings, lit);
      }
    }
  }
  return lit;
}

std::int32_t Rink::markedRings() const {
  return static_cast<std::int32_t>(std::min(rules_->rings.size(), MarkedRings));
}

std::int32_t Rink::points(std::int32_t ring) const {
  return rules_->rings.at(static_cast<std::size_t>(ring - 1)).points;
}

} // namespace dwe::game::curling
