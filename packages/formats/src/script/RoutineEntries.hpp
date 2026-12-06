#pragma once

#include <cstddef>
#include <map>
#include <set>
#include <vector>

#include "script/ScriptControlFlow.hpp"

namespace dwe::formats::script::structuring {

// The entry instructions of the script's routines, and the shared tails that a structured routine
// asks for.
class RoutineEntries {
public:
  explicit RoutineEntries(const std::vector<Routine>& routines);

  [[nodiscard]] bool contains(std::size_t instruction) const {
    return entries_.contains(instruction);
  }

  // The blocks the entries start.
  [[nodiscard]] std::set<BlockId> blocks() const;

  // Adds new shared tails; returns those that were not routines yet, in order.
  std::vector<BlockStart> add(const std::vector<BlockStart>& tails);

private:
  std::map<std::size_t, BlockId> entries_; // entry instruction to the block it starts
};

// Whether the code reachable from a block holds at least `count` instructions.
bool reachesAtLeast(const ControlFlowGraph& graph, BlockId start, std::size_t count);

} // namespace dwe::formats::script::structuring
