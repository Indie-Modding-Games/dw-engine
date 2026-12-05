#pragma once

#include <cstddef>
#include <map>
#include <vector>

#include "dominance.hpp"

namespace dwe::formats::script {

inline constexpr std::size_t NoLoop = NoNode;

struct NaturalLoop {
  std::size_t header = 0;
  std::vector<bool> body;      // by node
  std::size_t size = 0;        // nodes in the body
  std::size_t parent = NoLoop; // the innermost loop around this one
  std::size_t follow = NoNode; // where a break goes: the exit the loop's paths join at, if any
};

// The loops of one routine's flow graph: its back edges, the natural loops they close and how they
// nest, the graph without the back edges, and where each loop's breaks go.
class RoutineLoops {
public:
  RoutineLoops(const Digraph& flow, const std::vector<std::size_t>& dominators);

  // The flow graph without the back edges.
  [[nodiscard]] const Digraph& acyclic() const { return acyclic_; }
  [[nodiscard]] bool irreducible() const { return irreducible_; }
  [[nodiscard]] const std::vector<NaturalLoop>& loops() const { return loops_; }
  [[nodiscard]] std::size_t loopOf(std::size_t node) const { return innermostLoop_[node]; }
  [[nodiscard]] std::size_t loopHeadedBy(std::size_t node) const { return headedLoop_[node]; }
  [[nodiscard]] std::size_t levelOf(std::size_t node) const;
  [[nodiscard]] std::size_t forwardPredecessors(std::size_t node) const {
    return forwardPredecessors_[node];
  }

  // Sets each loop's follow from the post-dominators of the acyclic graph with a virtual exit
  // (node `flow.size()`).
  void findFollows(const Digraph& flow, const std::vector<std::size_t>& postDominators);

private:
  std::map<std::size_t, std::vector<std::size_t>>
  findBackEdges(const Digraph& flow, const std::vector<std::size_t>& dominators);
  [[nodiscard]] static NaturalLoop collectBody(std::size_t header,
                                               const std::vector<std::size_t>& latches,
                                               const Digraph& predecessors);
  void nestLoops(std::size_t nodes);
  [[nodiscard]] bool isAround(const NaturalLoop& loop, std::size_t node) const;
  [[nodiscard]] std::map<std::size_t, std::size_t> exitEdgesOf(const NaturalLoop& loop,
                                                               const Digraph& flow) const;

  Digraph acyclic_;
  std::vector<NaturalLoop> loops_;
  std::vector<std::size_t> innermostLoop_;
  std::vector<std::size_t> headedLoop_;
  std::vector<std::size_t> forwardPredecessors_;
  bool irreducible_ = false;
};

} // namespace dwe::formats::script
