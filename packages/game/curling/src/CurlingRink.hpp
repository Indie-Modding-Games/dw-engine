#pragma once

#include <CurlingEventLog.hpp>
#include <CurlingTurn.hpp>
#include <CurlingTypes.hpp>
#include <RulesetRandom.hpp>

#include <cstdint>

namespace dwe::game::curling {

// The ice and its stones (kar.c: KAR_setupMatch's racks and obstacles, KAR_tickStones and the
// collisions, KAR_checkStonesStopped, KAR_classifyStoneRings).
class Rink {
public:
  explicit Rink(const CurlingRules& rules) : rules_{&rules} {}

  [[nodiscard]] const AllTeams& teams() const { return teams_; }
  [[nodiscard]] AllTeams& teams() { return teams_; }
  [[nodiscard]] const Stone& stone(StoneRef at) const {
    return teams_.at(at.team).stones.at(at.index);
  }
  [[nodiscard]] Stone& stone(StoneRef at) { return teams_.at(at.team).stones.at(at.index); }

  // KAR_setupMatch: the racks' stones (all four types in order for the demonstration) and the
  // obstacles, with the original's draws in order.
  void setup(bool demonstration, ruleset::Random& random);
  // KAR_tickStones and KAR_updateCollisions: one frame of the stones on the ice.
  void tick(const TurnState& turn, EventLog& events);
  // KAR_checkStonesStopped while the stones roll: whether all of them stopped. A stone at rest
  // near the throwers goes out.
  bool settle();
  // KAR_classifyStoneRings: the ring each stone rests in, the last ring kept as the previous one.
  void classifyRings();
  // KAR_updateRingMarkers while the stones roll: bit i, ring i holds a sliding stone (each stone
  // lights the first ring not yet lit that holds it).
  [[nodiscard]] std::uint32_t ringsUnderSlidingStones() const;
  // The rings with map objects (MAIN_D_80134A48).
  [[nodiscard]] std::int32_t markedRings() const;
  [[nodiscard]] std::int32_t points(std::int32_t ring) const;

private:
  const CurlingRules* rules_;
  AllTeams teams_{};
};

} // namespace dwe::game::curling
