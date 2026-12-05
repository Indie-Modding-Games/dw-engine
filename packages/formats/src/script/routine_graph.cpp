#include "routine_graph.hpp"

#include <unordered_map>
#include <utility>

namespace dwe::formats::script {

namespace {

// Post-dominators of the acyclic graph with a virtual exit. Ends and edges back to a loop's head
// lead to the exit: Lua has no continue, so code after a branch that may start the loop over cannot
// be shared by both arms.
std::vector<std::size_t> findPostDominators(const Digraph& flow, const Digraph& acyclic) {
  const std::size_t exit = flow.size();
  Digraph withExit = acyclic;
  withExit.successors.emplace_back();
  for (std::size_t node = 0; node < exit; ++node) {
    if (withExit.successors[node].size() < flow.successors[node].size() ||
        withExit.successors[node].empty()) {
      withExit.successors[node].push_back(exit);
    }
  }
  return immediateDominators(reverseGraph(withExit), exit);
}

} // namespace

RoutineGraph::RoutineGraph(const ControlFlowGraph& graph, BlockId entry,
                           const std::set<BlockId>& boundaries)
    : RoutineGraph(collectBlocks(graph, entry, boundaries)) {}

RoutineGraph::RoutineGraph(Blocks collected)
    : blocks_(std::move(collected.blocks)), boundary_(std::move(collected.boundary)),
      flow_(std::move(collected.flow)), nesting_(flow_, immediateDominators(flow_, 0)),
      postDominators_(findPostDominators(flow_, nesting_.acyclic())) {
  nesting_.findFollows(flow_, postDominators_);
}

RoutineGraph::Blocks RoutineGraph::collectBlocks(const ControlFlowGraph& graph, BlockId entry,
                                                 const std::set<BlockId>& boundaries) {
  Blocks collected;
  std::unordered_map<BlockId, std::size_t> nodeOf;
  const auto nodeFor = [&](BlockId block) {
    const auto [found, inserted] = nodeOf.try_emplace(block, collected.blocks.size());
    if (inserted) {
      collected.blocks.push_back(block);
    }
    return found->second;
  };
  nodeFor(entry);
  for (std::size_t node = 0; node < collected.blocks.size(); ++node) {
    const bool boundary = node != 0 && boundaries.contains(collected.blocks[node]);
    collected.boundary.push_back(boundary);
    std::vector<std::size_t> successors;
    for (const BlockId successor :
         boundary ? std::vector<BlockId>{} : graph.blocks[collected.blocks[node]].successors) {
      successors.push_back(nodeFor(successor));
    }
    collected.flow.successors.push_back(std::move(successors));
  }
  return collected;
}

std::size_t RoutineGraph::joinAfter(std::size_t node) const {
  const std::size_t join = postDominators_[node];
  return join == size() ? NoNode : join;
}

} // namespace dwe::formats::script
