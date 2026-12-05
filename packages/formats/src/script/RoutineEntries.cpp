#include "script/RoutineEntries.hpp"

#include <algorithm>
#include <iterator>

namespace dwe::formats::script::structuring {

RoutineEntries::RoutineEntries(const std::vector<Routine>& routines) {
  for (const Routine& routine : routines) {
    entries_.emplace(routine.instruction, routine.entry);
  }
}

std::set<BlockId> RoutineEntries::blocks() const {
  std::set<BlockId> result;
  for (const auto& [instruction, block] : entries_) {
    result.insert(block);
  }
  return result;
}

std::vector<BlockStart> RoutineEntries::add(const std::vector<BlockStart>& tails) {
  std::vector<BlockStart> added;
  for (const BlockStart& tail : tails) {
    if (entries_.emplace(tail.instruction, tail.block).second) {
      added.push_back(tail);
    }
  }
  return added;
}

// Whether the code reachable from a block holds at least `count` instructions.
bool reachesAtLeast(const ControlFlowGraph& graph, BlockId start, std::size_t count) {
  std::vector<bool> seen(graph.blocks.size(), false);
  std::vector<BlockId> pending{start};
  std::size_t instructions = 0;
  while (!pending.empty() && instructions < count) {
    const BlockId block = pending.back();
    pending.pop_back();
    if (!seen[block]) {
      seen[block] = true;
      instructions += graph.blocks[block].count;
      std::ranges::copy(graph.blocks[block].successors, std::back_inserter(pending));
    }
  }
  return instructions >= count;
}

} // namespace dwe::formats::script::structuring
