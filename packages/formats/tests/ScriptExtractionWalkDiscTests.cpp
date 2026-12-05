#include <ScriptGuardedWalk.hpp>
#include <ScriptListing.hpp>
#include <ScriptWarps.hpp>
#include <TestSupportUserAssets.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>

#include "DiscWalk.hpp"

// The walk the extraction makes ends within a budget on every script of the user's disc, with
// guards that do not grow. Part of the gate.

namespace script = dwe::formats::script;

namespace {

using disc_walk::changesOf;
using disc_walk::loadScripts;
using disc_walk::lookupOf;
using disc_walk::Walked;

// How long the walk that the extraction makes may take for one script, all its sections, in the
// slowest build (the sanitized one). It takes a few seconds; the budget is what stops a walk that
// blows up, as one did when a recursion left a routine's summary unused
// (apps/docs/architecture/script-warps.md).
constexpr std::chrono::minutes ExtractionBudget{2};
// The most guard terms one map change of the disc may have. The walk gives 16 (script 174,
// 2026-10-22); twice that leaves room for a walk that keeps a few more decisions, and still stops
// one whose guards grow with every call.
constexpr std::size_t MaximumGuardTerms = 32;
// The recursions the extraction's walk of the disc cuts, all scripts together (2026-10-22). The
// walk is deterministic, so a change means it walks the routines differently: report it before
// changing the number.
constexpr std::size_t ExpectedRecursionCuts = 2134;

struct GuardTally {
  std::size_t changes = 0;
  std::size_t terms = 0;
  std::size_t mostTerms = 0;
  std::uint16_t mostTermsScript = 0;
  std::size_t recursionCuts = 0;
};

void walkWithinBudget(std::uint16_t id, const Walked& code, const script::ScriptLookup& lookup,
                      GuardTally& tally) {
  script::WalkMonitor monitor{.deadline = std::chrono::steady_clock::now() + ExtractionBudget,
                              .stopped = false,
                              .merges = 0,
                              .summarizedCalls = 0,
                              .summaryWalks = 0,
                              .recursionCuts = 0};
  const auto found = changesOf(id, code, lookup,
                               {.knownTriggers = {},
                                .othersClear = false,
                                .maximumPaths = script::DefaultMaximumPaths,
                                .maximumRoutineWalks = script::DefaultMaximumRoutineWalks,
                                .monitor = &monitor});
  INFO("script ", id);
  CHECK_FALSE(monitor.stopped);
  tally.changes += found.size();
  tally.recursionCuts += monitor.recursionCuts;
  // How long the paths' guards are: a chain of undecided routines could make them grow with every
  // call.
  for (const script::MapChange& change : found) {
    const std::size_t count = change.path.guard.terms.size();
    tally.terms += count;
    if (count > tally.mostTerms) {
      tally.mostTerms = count;
      tally.mostTermsScript = id;
    }
  }
}

bool isStartingRaised(std::int32_t trigger) {
  return std::ranges::contains(script::StartingPartnerRaisedTriggers, trigger);
}

void checkRaisedUntested(std::uint16_t id, const script::ListingInstruction& instruction) {
  for (const script::Condition& condition : instruction.conditions) {
    const auto tested = std::ranges::find(condition.arguments, script::ArgumentKind::Trigger,
                                          &script::Argument::kind);
    const bool testsRaised = condition.test == script::ConditionTest::Trigger &&
                             tested != condition.arguments.end() && isStartingRaised(tested->value);
    CHECK_MESSAGE(!testsRaised, "script ", id, ", offset ", instruction.offset,
                  " tests a starting partner's raised trigger");
  }
  for (const script::Argument& argument : instruction.arguments) {
    if (argument.kind == script::ArgumentKind::Trigger && isStartingRaised(argument.value)) {
      MESSAGE("script ", id, ", offset ", instruction.offset, " (", instruction.op,
              ") names trigger ", argument.value);
    }
  }
}

} // namespace

TEST_CASE("the user's disc: the extraction's walk of every script ends within its budget") {
  const auto discPath = dwe::test_support::userDisc();
  if (!discPath) {
    MESSAGE("DWE_DISC is not set: skipping the walk of the disc's scripts");
    return;
  }
  std::map<std::uint16_t, Walked> walked;
  loadScripts(*discPath, walked);
  const script::ScriptLookup lookup = lookupOf(walked);
  GuardTally tally;
  for (const auto& [id, code] : walked) {
    walkWithinBudget(id, code, lookup, tally);
  }
  MESSAGE(tally.changes, " map changes, ", tally.terms,
          " guard terms; the most on one change: ", tally.mostTerms, " (script ",
          tally.mostTermsScript, "); ", tally.recursionCuts, " recursion cuts");
  CHECK(tally.changes > 0);
  CHECK(tally.mostTerms <= MaximumGuardTerms);
  CHECK_MESSAGE(tally.recursionCuts == ExpectedRecursionCuts,
                "recursion cuts: ", tally.recursionCuts);

  // The walk of a new game knows the starting partners' raised triggers clear, though the game code
  // sets one of them first (data/new_game_story lists them as unknown); that is right only while no
  // script tests them.
  for (const auto& [id, code] : walked) {
    for (const script::ListingInstruction& instruction : code.listing.instructions) {
      checkRaisedUntested(id, instruction);
    }
  }
}
