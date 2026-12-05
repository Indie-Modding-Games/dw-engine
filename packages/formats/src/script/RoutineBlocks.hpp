#pragma once

#include <ScriptStructuring.hpp>

#include <cstddef>
#include <utility>

#include "routine_graph.hpp"

namespace dwe::formats::script::structuring {

void append(StatementList& out, StatementList more);
StatementList single(Statement&& statement);
BranchCondition conditionOf(const BasicBlock& block);

// The blocks of one routine's graph as statements: each block's run, the arms of its branch, and
// the state machine that holds for any graph.
class RoutineBlocks {
public:
  RoutineBlocks(const ControlFlowGraph& graph, const RoutineGraph& shape)
      : graph_(&graph), shape_(&shape) {}

  [[nodiscard]] const ControlFlowGraph& graph() const { return *graph_; }
  [[nodiscard]] const BasicBlock& blockOf(std::size_t node) const {
    return graph_->blocks[shape_->block(node)];
  }

  // What emitting a node costs the copy budget: its instructions, and at least 1 so that blocks
  // made only of an IF's test still count.
  [[nodiscard]] std::size_t costOf(std::size_t node) const;

  // The block's instructions. A Branch block's run leaves out its IF: the IF's entries only test
  // (they have no effect), so the if statement that the branch becomes stands for it.
  [[nodiscard]] StatementList runOf(std::size_t node) const;

  // The successors of a Branch as {when the condition holds, when it does not}.
  [[nodiscard]] std::pair<std::size_t, std::size_t> branchArms(std::size_t node) const;

  // Every block as a state of a dispatch loop: the form that holds for any graph.
  [[nodiscard]] StatementList stateMachine() const;

private:
  // How a state of the state machine picks the next one.
  [[nodiscard]] StatementList transitionOf(std::size_t node) const;

  const ControlFlowGraph* graph_;
  const RoutineGraph* shape_;
};

} // namespace dwe::formats::script::structuring
