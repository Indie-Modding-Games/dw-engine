#pragma once

#include <ScriptStructuring.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <vector>

#include "routine_graph.hpp"
#include "script/RoutineBlocks.hpp"
#include "script/RoutineEntries.hpp"
#include "script/RoutineTails.hpp"

namespace dwe::formats::script::structuring {

using Statements = std::expected<StatementList, FallbackReason>;

// How the walk comes to a node.
enum class Arrival : std::uint8_t {
  Jump,      // along an edge of the graph
  Join,      // after a statement it just closed, where that statement's paths meet
  LoopEntry, // at the head of a loop it is opening
};

// Turns one routine's graph into nested statements, walking it from the entry: a branch becomes an
// if/else whose arms meet again at the branch's post-dominator, a natural loop becomes a loop whose
// exits break to its follow, another routine's entry becomes a tail call, and code that several
// paths reach outside every loop becomes a shared tail when it is long enough (a copy otherwise).
// What this cannot express (an irreducible loop, a jump out of two loops at once, too many copies)
// fails, and the routine becomes a state machine instead.
class RoutineStructurer {
public:
  RoutineStructurer(const ControlFlowGraph& graph, const Routine& routine,
                    const RoutineEntries& entries, const StructuringOptions& options);

  Statements structure();

  [[nodiscard]] const std::vector<BlockStart>& sharedTails() const { return tails_.found(); }

  [[nodiscard]] StatementList stateMachine() const { return blocks_.stateMachine(); }

private:
  // Where the walk goes on after a statement: a node and how it comes there; nothing when the
  // path ends.
  struct Step {
    std::size_t node = NoNode;
    Arrival arrival = Arrival::Jump;
  };
  using Next = std::expected<std::optional<Step>, FallbackReason>;

  // The code from `node` until `stop` (or the path's end).
  Statements walk(std::size_t node, std::size_t stop, Arrival arrival);
  Next enterLoop(std::size_t loop, StatementList& out);
  Next stepAfterRun(std::size_t node, std::size_t stop, StatementList& out);
  std::optional<Statements> leave(std::size_t node, Arrival arrival);
  std::optional<Statements> loopExit(std::size_t node);
  Statements pay(std::size_t cost, StatementList&& statements);
  [[nodiscard]] std::size_t joinOf(std::size_t node) const;
  Statements emitIf(std::size_t node, std::size_t join);
  Statements emitChoice(std::size_t node, std::size_t join);

  RoutineGraph shape_;
  RoutineBlocks blocks_;
  RoutineTails tails_;
  std::vector<std::size_t> frames_; // the loops the walk is inside, outermost first
  std::size_t copied_ = 0;
  std::size_t copyLimit_ = 0;
};

} // namespace dwe::formats::script::structuring
