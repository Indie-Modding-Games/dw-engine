#include "script/RoutineBlocks.hpp"

#include <algorithm>
#include <iterator>

namespace dwe::formats::script::structuring {

void append(StatementList& out, StatementList more) {
  std::ranges::move(more, std::back_inserter(out));
}

StatementList single(Statement&& statement) {
  StatementList list;
  list.push_back(std::move(statement));
  return list;
}

BranchCondition conditionOf(const BasicBlock& block) {
  return {.instruction = block.terminator.instruction, .entry = block.terminator.entry};
}

std::size_t RoutineBlocks::costOf(std::size_t node) const {
  return std::max<std::size_t>(blockOf(node).count, 1);
}

StatementList RoutineBlocks::runOf(std::size_t node) const {
  const BasicBlock& block = blockOf(node);
  if (block.count == 0) {
    return {};
  }
  return single({RunStatement{.first = block.first, .count = block.count}});
}

std::pair<std::size_t, std::size_t> RoutineBlocks::branchArms(std::size_t node) const {
  const auto& successors = shape_->successors(node);
  return blockOf(node).terminator.jumpsWhenTrue ? std::pair{successors[0], successors[1]}
                                                : std::pair{successors[1], successors[0]};
}

StatementList RoutineBlocks::stateMachine() const {
  StateMachineStatement machine{.initial = 0, .states = {}};
  for (std::size_t node = 0; node < shape_->size(); ++node) {
    StatementList body;
    if (shape_->isBoundary(node)) {
      body.push_back({TailCallStatement{.instruction = blockOf(node).first}});
    } else {
      body = runOf(node);
      append(body, transitionOf(node));
    }
    machine.states.push_back({.state = node, .body = std::move(body)});
  }
  StatementList body;
  body.push_back({std::move(machine)});
  return body;
}

StatementList RoutineBlocks::transitionOf(std::size_t node) const {
  const BasicBlock& block = blockOf(node);
  const auto setState = [](std::size_t state) {
    return single({SetStateStatement{.state = state}});
  };
  switch (block.terminator.kind) {
  case TerminatorKind::Exit:
    return {};
  case TerminatorKind::FallThrough:
  case TerminatorKind::Jump:
    return setState(shape_->successors(node).front());
  case TerminatorKind::Branch: {
    const auto [whenTrue, whenFalse] = branchArms(node);
    return single({IfStatement{.condition = conditionOf(block),
                               .whenTrue = setState(whenTrue),
                               .whenFalse = setState(whenFalse)}});
  }
  case TerminatorKind::Choice: {
    ChoiceStatement choice{.instruction = block.terminator.instruction, .arms = {}};
    for (const std::size_t successor : shape_->successors(node)) {
      choice.arms.push_back(setState(successor));
    }
    return single({std::move(choice)});
  }
  }
  return {};
}

} // namespace dwe::formats::script::structuring
