#pragma once

// The fixed world a story_lua run reads and what a run gives back, for the Lua emitter's parity
// tests (story_lua_harness.hpp).

#include <ScriptListing.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace story_lua {

using dwe::formats::script::ConditionTest;
using dwe::formats::script::FlowRole;
using dwe::formats::script::ListingInstruction;
using dwe::formats::script::ScriptListing;

constexpr std::size_t TriggerCount = 800;
constexpr std::size_t TableSize = 256;
constexpr std::int32_t SignedStat = 9;
constexpr std::uint32_t PlayerEntity = 0xFD;
constexpr std::uint32_t PartnerEntity = 0xFC;
// How many calls a run records before it is cut.
constexpr std::size_t EventLimit = 200;
// How long a run goes before it is cut: how many instructions the reference runs and how many Lua
// VM instructions the module runs. A run is cut by these only in a loop that makes few calls or
// none.
struct RunLimits {
  std::size_t referenceSteps = 0;
  int luaInstructions = 0;
  // Whether two cut runs must make the same calls. The reference counts listing instructions and
  // Lua counts VM instructions, so with low limits a loop is cut after different numbers of rounds
  // on each side; then two cut runs agree when the calls of one start the calls of the other.
  bool exactCuts = false;
};
// What every commit runs. A loop that makes a call less often than about every 25 reference steps
// is cut before EventLimit calls, so only the calls both sides made before their cut are compared.
constexpr RunLimits FastLimits{
    .referenceSteps = 5000, .luaInstructions = 25000, .exactCuts = false};
// High enough that a random listing's loop with a call reaches EventLimit calls on both sides
// before either limit, so cut runs must match call for call, as must the status.
constexpr RunLimits FullLimits{
    .referenceSteps = 100000, .luaInstructions = 1000000, .exactCuts = true};
constexpr std::size_t PickCount = EventLimit + 1;

// What the reads of the IF tests see, the same for a whole run.
struct World {
  std::vector<bool> triggers = std::vector<bool>(TriggerCount);
  std::array<std::uint32_t, TableSize> vars{};
  std::array<std::int32_t, TableSize> stats{}; // 0..65535, but -32768..32767 for stat 9
  std::array<std::uint32_t, TableSize> cards{};
  std::array<std::uint32_t, TableSize> items{};
  std::array<bool, TableSize> moves{};
  std::uint32_t condition = 0;
  std::uint32_t money = 0;
  std::vector<std::uint32_t> picks; // the selection picks, in order: option pick % (count + 1)
};

class Random {
public:
  explicit Random(std::uint32_t seed) : state_((seed * 2654435761U) + 1U) {}

  std::uint32_t next(std::uint32_t bound) {
    state_ = (state_ * 1664525U) + 1013904223U;
    return (state_ >> 8U) % bound;
  }

private:
  std::uint32_t state_;
};

// A world of small values, so the comparisons of a random listing go both ways.
inline World randomWorld(std::uint32_t seed) {
  Random random{seed};
  World world;
  for (std::size_t index = 0; index < TriggerCount; ++index) {
    world.triggers[index] = random.next(2) == 0;
  }
  constexpr std::array<std::int32_t, 4> UnsignedValues = {0, 1, 2, 0xFFFF};
  constexpr std::array<std::int32_t, 4> SignedValues = {-2, -1, 0, 1};
  for (std::size_t index = 0; index < TableSize; ++index) {
    world.vars[index] = random.next(4);
    world.stats[index] = UnsignedValues.at(random.next(4));
    world.cards[index] = random.next(3);
    world.items[index] = random.next(3);
    world.moves[index] = random.next(2) == 0;
  }
  world.stats[SignedStat] = SignedValues.at(random.next(4));
  world.condition = random.next(TableSize);
  constexpr std::array<std::uint32_t, 4> Money = {0, 1, 2, 0xFFFFFFFFU};
  world.money = Money.at(random.next(4));
  for (std::size_t index = 0; index < PickCount; ++index) {
    world.picks.push_back(random.next(1U << 16U));
  }
  return world;
}

struct Outcome {
  std::vector<std::string> events;
  std::string
      status; // "ended", "returned" (a jump_return with nothing to return to), "cut" or "error"

  bool operator==(const Outcome&) const = default;
};

// Two runs agree when they are equal or, with limits that are not exactCuts, when both were cut and
// the calls of one start the calls of the other.
inline bool sameRun(const Outcome& actual, const Outcome& expected, const RunLimits& limits) {
  if (limits.exactCuts || actual.status != "cut" || expected.status != "cut") {
    return actual == expected;
  }
  const std::size_t common = std::min(actual.events.size(), expected.events.size());
  return std::equal(actual.events.begin(),
                    actual.events.begin() + static_cast<std::ptrdiff_t>(common),
                    expected.events.begin());
}

inline std::string describe(const Outcome& outcome) {
  std::string out = outcome.status + ":";
  for (const std::string& event : outcome.events) {
    out += " " + event;
  }
  return out;
}

} // namespace story_lua
