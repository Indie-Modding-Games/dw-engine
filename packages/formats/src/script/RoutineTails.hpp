#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "routine_graph.hpp"
#include "script/RoutineBlocks.hpp"
#include "script/RoutineEntries.hpp"

namespace dwe::formats::script::structuring {

// The tail calls a routine makes where a jump reaches another routine's entry or code that several
// paths share; that code becomes a new shared tail when it is long enough.
class RoutineTails {
public:
  RoutineTails(const RoutineBlocks& blocks, const RoutineGraph& shape,
               const RoutineEntries& entries, std::size_t sharedTailMinimum)
      : blocks_(&blocks), shape_(&shape), entries_(&entries),
        sharedTailMinimum_(sharedTailMinimum) {}

  // The tail call a jump to the node becomes; nothing when the node is code to emit here.
  std::optional<StatementList> at(std::size_t node);

  // The shared tails the routine asked for.
  [[nodiscard]] const std::vector<BlockStart>& found() const { return newTails_; }

private:
  const RoutineBlocks* blocks_;
  const RoutineGraph* shape_;
  const RoutineEntries* entries_;
  std::size_t sharedTailMinimum_;
  std::vector<BlockStart> newTails_;
};

} // namespace dwe::formats::script::structuring
