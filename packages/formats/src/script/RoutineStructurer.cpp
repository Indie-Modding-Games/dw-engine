#include "script/RoutineStructurer.hpp"

#include <algorithm>
#include <span>
#include <utility>

namespace dwe::formats::script::structuring {

RoutineStructurer::RoutineStructurer(const ControlFlowGraph& graph, const Routine& routine,
                                     const RoutineEntries& entries,
                                     const StructuringOptions& options)
    : shape_(graph, routine.entry, entries.blocks()), blocks_(graph, shape_),
      tails_(blocks_, shape_, entries, options.sharedTailMinimum) {
  std::size_t cost = 0;
  for (std::size_t node = 0; node < shape_.size(); ++node) {
    cost += blocks_.costOf(node);
  }
  copyLimit_ = options.duplicationLimit * std::max(cost, options.sharedTailMinimum);
}

Statements RoutineStructurer::structure() {
  if (shape_.irreducible()) {
    return std::unexpected{FallbackReason::Irreducible};
  }
  return walk(0, NoNode, Arrival::Join);
}

Statements RoutineStructurer::walk(std::size_t node, std::size_t stop, Arrival arrival) {
  StatementList out;
  while (node != stop) {
    if (auto left = arrival != Arrival::LoopEntry ? leave(node, arrival) : std::nullopt) {
      if (!*left) {
        return *left;
      }
      append(out, std::move(**left));
      return out;
    }
    if (shape_.isBoundary(node)) {
      out.push_back({TailCallStatement{.instruction = blocks_.blockOf(node).first}});
      return out;
    }
    const std::size_t loop = shape_.loopHeadedBy(node);
    const bool opensLoop = loop != NoLoop && !std::ranges::contains(frames_, loop);
    const Next next = opensLoop ? enterLoop(loop, out) : stepAfterRun(node, stop, out);
    if (!next) {
      return std::unexpected{next.error()};
    }
    if (!*next) {
      return out;
    }
    node = (*next)->node;
    arrival = (*next)->arrival;
  }
  return out;
}

RoutineStructurer::Next RoutineStructurer::enterLoop(std::size_t loop, StatementList& out) {
  frames_.push_back(loop);
  auto body = walk(shape_.loops()[loop].header, NoNode, Arrival::LoopEntry);
  frames_.pop_back();
  if (!body) {
    return std::unexpected{body.error()};
  }
  out.push_back({LoopStatement{.body = std::move(*body)}});
  const std::size_t follow = shape_.loops()[loop].follow;
  if (follow == NoNode) {
    return std::optional<Step>{};
  }
  return Step{.node = follow, .arrival = Arrival::Join};
}

// The node's run, then where its block goes: on to its successor, or through the statement its
// branch or choice becomes to where the arms meet.
RoutineStructurer::Next RoutineStructurer::stepAfterRun(std::size_t node, std::size_t stop,
                                                        StatementList& out) {
  auto run = pay(blocks_.costOf(node), blocks_.runOf(node));
  if (!run) {
    return std::unexpected{run.error()};
  }
  append(out, std::move(*run));
  const BasicBlock& block = blocks_.blockOf(node);
  switch (block.terminator.kind) {
  case TerminatorKind::Exit:
    return std::optional<Step>{};
  case TerminatorKind::FallThrough:
  case TerminatorKind::Jump:
    return Step{.node = shape_.successors(node).front(), .arrival = Arrival::Jump};
  case TerminatorKind::Branch:
  case TerminatorKind::Choice:
    break;
  }
  const std::size_t join = joinOf(node);
  const std::size_t armStop = join == NoNode ? stop : join;
  auto branched = block.terminator.kind == TerminatorKind::Branch ? emitIf(node, armStop)
                                                                  : emitChoice(node, armStop);
  if (!branched) {
    return std::unexpected{branched.error()};
  }
  append(out, std::move(*branched));
  if (join == NoNode) {
    return std::optional<Step>{};
  }
  return Step{.node = join, .arrival = Arrival::Join};
}

// The statements that end the current list at a node: none at the head of the loop the walk is in
// (the end of the body, so the loop repeats), a break at the loop's follow, a tail call to a
// routine or shared tail that a jump reaches, or a fallback for a way out of more than one loop.
// Nothing when the node is code to emit here.
std::optional<Statements> RoutineStructurer::leave(std::size_t node, Arrival arrival) {
  if (auto exit = loopExit(node)) {
    return exit;
  }
  if (arrival == Arrival::Jump && shape_.loopOf(node) == NoLoop) {
    if (auto tail = tails_.at(node)) {
      return Statements{std::move(*tail)};
    }
  }
  return std::nullopt;
}

std::optional<Statements> RoutineStructurer::loopExit(std::size_t node) {
  if (frames_.empty()) {
    return std::nullopt;
  }
  const NaturalLoop& inner = shape_.loops()[frames_.back()];
  if (node == inner.header) {
    return pay(1, StatementList{});
  }
  if (node == inner.follow) {
    return pay(1, single({BreakStatement{}}));
  }
  const auto outerFrames = std::span{frames_}.first(frames_.size() - 1);
  const bool headsOuterLoop = std::ranges::any_of(
      outerFrames, [&](std::size_t frame) { return shape_.loops()[frame].header == node; });
  const std::size_t level = shape_.levelOf(node);
  if (headsOuterLoop || (!inner.body[node] && level != inner.parent && level != NoLoop)) {
    return Statements{std::unexpected{FallbackReason::NestedExit}};
  }
  return std::nullopt;
}

// What emitting statements costs the copy budget: a run its instructions; a break or a loop's
// repeat 1 too, since arms that only do that still multiply when copied.
Statements RoutineStructurer::pay(std::size_t cost, StatementList&& statements) {
  copied_ += cost;
  if (copied_ > copyLimit_) {
    return std::unexpected{FallbackReason::Duplication};
  }
  return std::move(statements);
}

// Where the arms of a branch meet, if that is inside the loop the walk is in. Arms that meet only
// past the loop each end on their own (with a break, or at the loop's head), so no code follows a
// jump back to the head.
std::size_t RoutineStructurer::joinOf(std::size_t node) const {
  const std::size_t join = shape_.joinAfter(node);
  if (join == NoNode || frames_.empty()) {
    return join;
  }
  return shape_.loops()[frames_.back()].body[join] ? join : NoNode;
}

Statements RoutineStructurer::emitIf(std::size_t node, std::size_t join) {
  const auto [whenTrue, whenFalse] = blocks_.branchArms(node);
  auto trueArm = walk(whenTrue, join, Arrival::Jump);
  if (!trueArm) {
    return trueArm;
  }
  auto falseArm = walk(whenFalse, join, Arrival::Jump);
  if (!falseArm) {
    return falseArm;
  }
  return single({IfStatement{.condition = conditionOf(blocks_.blockOf(node)),
                             .whenTrue = std::move(*trueArm),
                             .whenFalse = std::move(*falseArm)}});
}

Statements RoutineStructurer::emitChoice(std::size_t node, std::size_t join) {
  ChoiceStatement statement{.instruction = blocks_.blockOf(node).terminator.instruction,
                            .arms = {}};
  for (const std::size_t successor : shape_.successors(node)) {
    auto arm = walk(successor, join, Arrival::Jump);
    if (!arm) {
      return arm;
    }
    statement.arms.push_back(std::move(*arm));
  }
  return single({std::move(statement)});
}

} // namespace dwe::formats::script::structuring
