#include <ScriptStructuring.hpp>

#include <algorithm>
#include <expected>
#include <iterator>
#include <map>
#include <utility>

#include "script/RoutineEntries.hpp"
#include "script/RoutineStructurer.hpp"

namespace dwe::formats::script {

namespace {

using structuring::reachesAtLeast;
using structuring::RoutineEntries;
using structuring::RoutineStructurer;

// The blocks each routine reaches, stopping at none.
std::vector<std::size_t> routinesReaching(const ControlFlowGraph& graph,
                                          const std::vector<Routine>& routines) {
  std::vector<std::size_t> reaching(graph.blocks.size(), 0);
  for (const Routine& routine : routines) {
    std::vector<bool> seen(graph.blocks.size(), false);
    std::vector<BlockId> pending{routine.entry};
    while (!pending.empty()) {
      const BlockId block = pending.back();
      pending.pop_back();
      if (seen[block]) {
        continue;
      }
      seen[block] = true;
      ++reaching[block];
      std::ranges::copy(graph.blocks[block].successors, std::back_inserter(pending));
    }
  }
  return reaching;
}

// Code that several routines jump to (a common ending, a loop several sections enter) becomes a
// shared tail up front, so that each routine calls it instead of holding a copy, and a loop entered
// from several routines is a loop with one way in.
std::vector<BlockStart> sharedJumpTargets(const ControlFlowGraph& graph,
                                          const std::vector<Routine>& routines,
                                          const RoutineEntries& entries,
                                          const StructuringOptions& options) {
  const std::vector<std::size_t> reaching = routinesReaching(graph, routines);
  std::map<std::size_t, BlockId> targets; // by instruction, so the tails come in listing order
  for (const BasicBlock& block : graph.blocks) {
    if (block.terminator.kind != TerminatorKind::Jump) {
      continue;
    }
    const BlockId target = block.successors.front();
    const std::size_t instruction = graph.blocks[target].first;
    if (reaching[target] >= 2 && !entries.contains(instruction) &&
        reachesAtLeast(graph, target, options.sharedTailMinimum)) {
      targets.emplace(instruction, target);
    }
  }
  std::vector<BlockStart> tails;
  tails.reserve(targets.size());
  for (const auto& [instruction, target] : targets) {
    tails.push_back({.instruction = instruction, .block = target});
  }
  return tails;
}

} // namespace

core::Result<StructuredScript> structureScript(const ScriptListing& listing,
                                               const StructuringOptions& options) {
  auto flow = buildScriptFlow(listing);
  if (!flow) {
    return std::unexpected{flow.error()};
  }
  std::vector<Routine> routines = flow->routines;
  RoutineEntries entries{routines};
  for (const BlockStart& tail :
       entries.add(sharedJumpTargets(flow->graph, routines, entries, options))) {
    routines.push_back(
        {.kind = RoutineKind::SharedTail, .instruction = tail.instruction, .entry = tail.block});
  }
  StructuredScript script;
  for (std::size_t index = 0; index < routines.size(); ++index) {
    const Routine routine = routines[index];
    RoutineStructurer structurer{flow->graph, routine, entries, options};
    StructuredRoutine structured{.kind = routine.kind,
                                 .section = routine.section,
                                 .instruction = routine.instruction,
                                 .body = {},
                                 .fallback = std::nullopt};
    if (auto body = structurer.structure()) {
      structured.body = std::move(*body);
      for (const BlockStart& tail : entries.add(structurer.sharedTails())) {
        routines.push_back({.kind = RoutineKind::SharedTail,
                            .instruction = tail.instruction,
                            .entry = tail.block});
      }
    } else {
      structured.fallback = body.error();
      structured.body = structurer.stateMachine();
    }
    script.routines.push_back(std::move(structured));
  }
  return script;
}

} // namespace dwe::formats::script
