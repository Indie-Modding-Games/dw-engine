#include "script/RoutineTails.hpp"

#include <algorithm>

namespace dwe::formats::script::structuring {

std::optional<StatementList> RoutineTails::at(std::size_t node) {
  const BasicBlock& block = blocks_->blockOf(node);
  if (blocks_->graph().blockAt(block.first) != shape_->block(node) || node == 0) {
    return std::nullopt;
  }
  const bool known = entries_->contains(block.first) ||
                     std::ranges::contains(newTails_, block.first, &BlockStart::instruction);
  const bool shared = shape_->forwardPredecessors(node) >= 2 &&
                      reachesAtLeast(blocks_->graph(), shape_->block(node), sharedTailMinimum_);
  if (!known && !shared) {
    return std::nullopt;
  }
  if (!known) {
    newTails_.push_back({.instruction = block.first, .block = shape_->block(node)});
  }
  return single({TailCallStatement{.instruction = block.first}});
}

} // namespace dwe::formats::script::structuring
