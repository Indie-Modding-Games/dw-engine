#pragma once

#include <array>
#include <cstdint>

namespace dwe::modules {

// A step of the game loop. Every fixed tick runs Input, Network, Simulation and Events in that
// order; every drawn frame then runs Present once.
enum class TickPhase : std::uint8_t {
  Input,
  Network,
  Simulation,
  Events,
  Present,
};

inline constexpr std::array TickPhases{TickPhase::Input, TickPhase::Network, TickPhase::Simulation,
                                       TickPhase::Events};

} // namespace dwe::modules
