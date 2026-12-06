#pragma once

#include <cstddef>
#include <set>
#include <vector>

#include "dominance.hpp"
#include "script/RoutineLoops.hpp"
#include "script/ScriptControlFlow.hpp"

// The analysis of one routine for the structuring pass: its blocks, dominators, loops and
// post-dominators.
namespace dwe::formats::script {

class RoutineGraph {
public:
  // `boundaries` are the entries of other routines: the graph stops there, as the routine calls
  // them as tails.
  RoutineGraph(const ControlFlowGraph& graph, BlockId entry, const std::set<BlockId>& boundaries);

  // Nodes are the routine's blocks, numbered from 0 (the entry).
  [[nodiscard]] std::size_t size() const { return blocks_.size(); }
  [[nodiscard]] BlockId block(std::size_t node) const { return blocks_[node]; }
  [[nodiscard]] const std::vector<std::size_t>& successors(std::size_t node) const {
    return flow_.successors[node];
  }

  // Whether a node is the entry of another routine, which this one calls as its tail.
  [[nodiscard]] bool isBoundary(std::size_t node) const { return boundary_[node]; }

  // Whether some loop of the routine has more than one way in.
  [[nodiscard]] bool irreducible() const { return nesting_.irreducible(); }

  [[nodiscard]] const std::vector<NaturalLoop>& loops() const { return nesting_.loops(); }
  // The innermost loop whose body holds a node, or NoLoop.
  [[nodiscard]] std::size_t loopOf(std::size_t node) const { return nesting_.loopOf(node); }
  // The loop a node heads, or NoLoop.
  [[nodiscard]] std::size_t loopHeadedBy(std::size_t node) const {
    return nesting_.loopHeadedBy(node);
  }
  // The loop a node's statement sits in: for a loop's head, the loop around that loop; else loopOf.
  [[nodiscard]] std::size_t levelOf(std::size_t node) const { return nesting_.levelOf(node); }

  // Where the paths from a node meet again once the loops' back edges are taken out, or NoNode if
  // they only end.
  [[nodiscard]] std::size_t joinAfter(std::size_t node) const;
  // How many edges other than back edges come into a node.
  [[nodiscard]] std::size_t forwardPredecessors(std::size_t node) const {
    return nesting_.forwardPredecessors(node);
  }

private:
  struct Blocks {
    std::vector<BlockId> blocks;
    std::vector<bool> boundary;
    Digraph flow;
  };

  explicit RoutineGraph(Blocks collected);
  [[nodiscard]] static Blocks collectBlocks(const ControlFlowGraph& graph, BlockId entry,
                                            const std::set<BlockId>& boundaries);

  std::vector<BlockId> blocks_;
  std::vector<bool> boundary_;
  Digraph flow_;
  RoutineLoops nesting_;
  std::vector<std::size_t>
      postDominators_; // over the acyclic graph plus a virtual exit (node size())
};

} // namespace dwe::formats::script
