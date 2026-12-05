#include <TestSupportUserAssets.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "DiscWalk.hpp"

// The proof that summarizing routines (WalkOptions::maximumRoutineWalks) finds what walking them in
// full finds, on the user's disc. Opt-in, and not part of the gate: the full walk of some scripts
// does not finish. Set DWE_WALK_PROOF to the scripts to compare ("all", or numbers and ranges:
// "165,166-221"), so that the proof runs in chunks; DWE_WALK_PROOF_LONG to give each script the
// long budget. A script whose full walk does not finish within the budget is proven by the
// fallback: the walks that summarize later (FallbackRoutineWalks) give what the summarized walk
// gives. apps/docs/architecture/script-warps.md has the results. The test that the walk the
// extraction makes ends within a budget on every script, part of the gate, is in
// ScriptExtractionWalkDiscTests.cpp.

namespace script = dwe::formats::script;

namespace {

using disc_walk::ChangeKey;
using disc_walk::changesOf;
using disc_walk::flowReached;
using disc_walk::keyOf;
using disc_walk::keysOf;
using disc_walk::loadScripts;
using disc_walk::lookupOf;
using disc_walk::Walked;
using disc_walk::walkOptions;

constexpr std::string_view ProofVariable = "DWE_WALK_PROOF";
constexpr std::string_view LongVariable = "DWE_WALK_PROOF_LONG";
constexpr std::string_view AllScripts = "all";
// How long the walk compared with may take for one script, all its sections.
constexpr std::chrono::minutes Budget{10};
constexpr std::chrono::minutes LongBudget{60};
// The bound on a statement's paths that the merge check walks with: far above DefaultMaximumPaths,
// so that what merging at the default loses shows against it.
constexpr std::size_t LargeMaximumPaths = 4096;
// A script the merge check cannot compare: its walk with LargeMaximumPaths still merges or does not
// end within the budget. Each one says why; none is known yet (the proof measures it).
struct MergeException {
  std::uint16_t script = 0;
  std::string_view reason;
};
constexpr std::array<MergeException, 0> MergeExceptions{};
// A script whose walk with LargeMaximumPaths still merges: a precision note, not a failure. The
// merge check still compares it (the same map changes, no structured guard made up) and only does
// not ask the larger walk to end without merging; a script listed here that no longer merges fails,
// so the list stays current. Measured 2026-10-22 (merges with DefaultMaximumPaths, then with
// LargeMaximumPaths); none of their map changes is after a merge.
struct StillMerging {
  std::uint16_t script = 0;
  std::string_view reason;
};
constexpr std::array<StillMerging, 9> MergeStillMerges = {{
    {.script = 165,
     .reason = "150 merges, 130 with 4096 paths; the summarized walk is proven by fallback"},
    {.script = 168,
     .reason = "69 merges, 11 with 4096 paths; the summarized walk is proven by the full walk"},
    {.script = 176,
     .reason = "4 merges, 2 with 4096 paths; the summarized walk is proven by the full walk"},
    {.script = 199,
     .reason = "90 merges, 16 with 4096 paths; the summarized walk is proven by the full walk"},
    {.script = 200,
     .reason = "90 merges, 16 with 4096 paths; the summarized walk is proven by the full walk"},
    {.script = 201,
     .reason = "90 merges, 16 with 4096 paths; the summarized walk is proven by the full walk"},
    {.script = 202,
     .reason = "90 merges, 16 with 4096 paths; the summarized walk is proven by the full walk"},
    {.script = 211,
     .reason = "150 merges, 130 with 4096 paths; the summarized walk is proven by fallback"},
    {.script = 214,
     .reason = "69 merges, 11 with 4096 paths; the summarized walk is proven by the full walk"},
}};
// A map change the static check does not count: no path of the walk gets to it, and the flow from a
// section only gets to it by a side of a test that never runs. Each one says why.
struct StaticUnreachable {
  std::uint16_t script = 0;
  std::uint32_t offset = 0;
  std::string_view reason;
};
constexpr std::uint16_t DeadWarpsScript = 124;
constexpr std::uint16_t DeadWarpsTrigger = 221;
constexpr std::string_view DeadWarpsReason =
    "on the false side of a test of trigger 221, which the script sets at offset 0x56c on every path to it";
// The map changes on the true side of the tests of trigger 221 (at 0x59c and 0x5fc) the dead ones
// are under. The walk hands an IF to no filter (it walks it as a statement), so the check looks at
// what runs after it: every path that gets to these knows 221 set, so it took the true side, and
// none gets to the dead ones (the static check).
constexpr std::array<std::uint32_t, 6> LiveWarpsBesideDead = {0x5e4, 0x5f4, 0x5f8,
                                                              0x644, 0x654, 0x658};
constexpr std::array<StaticUnreachable, 6> StaticUnreachables = {{
    {.script = DeadWarpsScript, .offset = 0x5c0, .reason = DeadWarpsReason},
    {.script = DeadWarpsScript, .offset = 0x5d0, .reason = DeadWarpsReason},
    {.script = DeadWarpsScript, .offset = 0x5d4, .reason = DeadWarpsReason},
    {.script = DeadWarpsScript, .offset = 0x620, .reason = DeadWarpsReason},
    {.script = DeadWarpsScript, .offset = 0x630, .reason = DeadWarpsReason},
    {.script = DeadWarpsScript, .offset = 0x634, .reason = DeadWarpsReason},
}};
// The walks of a routine before it is summarized that the fallback of a script whose full walk does
// not finish compares: each must give what DefaultMaximumRoutineWalks gives.
constexpr std::array<std::size_t, 2> FallbackRoutineWalks = {256, 1024};
std::optional<std::string> variable(std::string_view name) {
  const char* value = std::getenv(std::string{name}.c_str());
  if (value == nullptr || *value == '\0') {
    return std::nullopt;
  }
  return std::string{value};
}

// "all", or numbers and ranges separated by commas.
std::set<std::uint16_t> scriptsIn(std::string_view text, std::size_t count) {
  std::set<std::uint16_t> scripts;
  if (text == AllScripts) {
    for (std::size_t id = 0; id < count; ++id) {
      scripts.insert(static_cast<std::uint16_t>(id));
    }
    return scripts;
  }
  while (!text.empty()) {
    const std::size_t comma = text.find(',');
    const std::string item{text.substr(0, comma)};
    const std::size_t dash = item.find('-');
    const auto first = static_cast<std::uint16_t>(std::stoul(item.substr(0, dash)));
    const auto last = dash == std::string::npos
                          ? first
                          : static_cast<std::uint16_t>(std::stoul(item.substr(dash + 1)));
    for (std::uint32_t id = first; id <= last; ++id) {
      scripts.insert(static_cast<std::uint16_t>(id));
    }
    text = comma == std::string_view::npos ? std::string_view{} : text.substr(comma + 1);
  }
  return scripts;
}

long long millisecondsSince(std::chrono::steady_clock::time_point start) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() -
                                                               start)
      .count();
}

std::string listOf(const std::vector<std::uint16_t>& scripts) {
  std::string list;
  for (const std::uint16_t id : scripts) {
    list += (list.empty() ? "" : " ") + std::to_string(id);
  }
  return list;
}

const StaticUnreachable* staticUnreachable(std::uint16_t script, std::uint32_t offset) {
  const auto found = std::ranges::find_if(StaticUnreachables, [&](const StaticUnreachable& entry) {
    return entry.script == script && entry.offset == offset;
  });
  return found == StaticUnreachables.end() ? nullptr : &*found;
}

// The paths of a section of script 124 to the map change at `index` (`offset`), each checked to
// know trigger 221 set.
std::size_t pathsKnowingDeadWarpsTrigger(const script::ScriptLookup& lookup, std::uint16_t section,
                                         std::uint32_t offset, std::size_t index) {
  const auto found = script::walkSection(
      DeadWarpsScript, section, lookup,
      [&](const script::ListingInstruction& instruction) { return instruction.offset == offset; });
  std::size_t paths = 0;
  for (const script::GuardedInstruction& path : found) {
    if (path.place.script != DeadWarpsScript || path.place.instruction != index) {
      continue;
    }
    ++paths;
    CHECK(std::ranges::contains(path.state,
                                script::TriggerEffect{.trigger = DeadWarpsTrigger, .set = true}));
  }
  return paths;
}

// Every path of script 124 to the map changes on the true side of the tests that guard its dead
// ones knows trigger 221 set: it went through those tests knowing it, so their false side never
// runs.
void checkDeadWarpsTests(const std::map<std::uint16_t, Walked>& walked,
                         const script::ScriptLookup& lookup) {
  const Walked& code = walked.at(DeadWarpsScript);
  for (const std::uint32_t offset : LiveWarpsBesideDead) {
    INFO("script ", DeadWarpsScript, ", the map change at offset ", offset);
    const auto index = code.listing.indexAt(offset);
    if (!index) {
      FAIL("no instruction at the map change's offset");
      return;
    }
    std::size_t paths = 0;
    for (const script::ListingSection& section : code.listing.runnableSections()) {
      paths += pathsKnowingDeadWarpsTrigger(lookup, section.id, offset, *index);
    }
    CHECK(paths > 0);
  }
}

// The summarized walk of every script: its map changes, wherever they are, for the static check.
struct SummarizedWalks {
  std::set<ChangeKey> foundAnywhere;
  std::map<std::uint16_t, std::vector<script::MapChange>> changes;
  std::map<std::uint16_t, std::size_t> merges;
};

SummarizedWalks summarizeAll(const std::map<std::uint16_t, Walked>& walked,
                             const script::ScriptLookup& lookup) {
  SummarizedWalks summarized;
  script::WalkMonitor total;
  for (const auto& [id, code] : walked) {
    script::WalkMonitor monitor;
    auto changes =
        changesOf(id, code, lookup, walkOptions(script::DefaultMaximumRoutineWalks, monitor));
    for (const script::MapChange& change : changes) {
      summarized.foundAnywhere.insert(keyOf(change));
    }
    total.merges += monitor.merges;
    total.summarizedCalls += monitor.summarizedCalls;
    total.summaryWalks += monitor.summaryWalks;
    total.recursionCuts += monitor.recursionCuts;
    summarized.changes.emplace(id, std::move(changes));
    summarized.merges.emplace(id, monitor.merges);
  }
  MESSAGE("every script: ", total.merges, " merges of more than ", script::DefaultMaximumPaths,
          " paths, ", total.summarizedCalls, " summarized calls, ", total.summaryWalks,
          " summary walks, ", total.recursionCuts, " recursion cuts");
  return summarized;
}

struct ProofTally {
  std::size_t notFound = 0;
  std::size_t shadowed = 0;
  std::size_t mergeUnfinished = 0;
  std::size_t stillMerging = 0;
  std::size_t mergeDifferentChanges = 0;
  std::size_t madeUpGuards = 0;
  std::size_t differentChanges = 0;
  std::size_t differentGuards = 0;
  std::vector<std::uint16_t> byFallback;
  std::vector<std::uint16_t> unproven;
};

// The instructions the flow of a script gets to from its runnable sections, and from all of them.
struct FlowReach {
  std::set<std::size_t> runnable;
  std::set<std::size_t> any;
};

// The checks of one script against the summarized walk of every script.
class ScriptProof {
public:
  ScriptProof(const std::map<std::uint16_t, Walked>& walked, const script::ScriptLookup& lookup,
              const SummarizedWalks& summarized, std::chrono::minutes budget)
      : walked_(&walked), lookup_(&lookup), summarized_(&summarized), budget_(budget) {}

  void prove(std::uint16_t id) {
    INFO("script ", id);
    checkFound(id);
    checkMerges(id);
    checkFullWalk(id);
  }

  [[nodiscard]] const ProofTally& tally() const { return tally_; }

private:
  // Every warp_to and teleport of the script is found, or the flow from its sections never gets
  // to it, or it is one of StaticUnreachable.
  void checkFound(std::uint16_t id) {
    const Walked& code = walked_->at(id);
    const FlowReach reach{.runnable = flowReached(code.listing, code.listing.runnableSections()),
                          .any = flowReached(code.listing, code.listing.sections)};
    for (std::size_t index = 0; index < code.listing.instructions.size(); ++index) {
      if (code.listing.instructions[index].role != script::FlowRole::MapChange) {
        continue;
      }
      const std::uint32_t offset = code.listing.instructions[index].offset;
      const bool found = std::ranges::any_of(summarized_->foundAnywhere, [&](const ChangeKey& key) {
        return std::get<0>(key) == id && std::get<1>(key) == index;
      });
      const auto* unreachable = staticUnreachable(id, offset);
      CHECK_MESSAGE((!found || unreachable == nullptr), "excepted but found at offset ", offset);
      if (!found) {
        noteNotFound(id, index, unreachable, reach);
      }
    }
  }

  void noteNotFound(std::uint16_t id, std::size_t index, const StaticUnreachable* unreachable,
                    const FlowReach& reach) {
    const std::uint32_t offset = walked_->at(id).listing.instructions[index].offset;
    if (unreachable != nullptr) {
      MESSAGE("script ", id, ": the map change at offset ", offset,
              " is unreachable: ", unreachable->reason);
    } else if (reach.runnable.contains(index)) {
      ++tally_.notFound;
      MESSAGE("script ", id, ": the map change at offset ", offset,
              " is in the flow of a section and the walk does not find it");
    } else if (reach.any.contains(index)) {
      ++tally_.shadowed;
      MESSAGE(
          "script ", id, ": the map change at offset ", offset,
          " is unreachable: only a section shadowed by an earlier one with the same id gets to it");
    } else {
      MESSAGE("script ", id, ": the map change at offset ", offset,
              " is unreachable: no flow from a section gets to it");
    }
  }

  // The merge check: if the script merged paths, a walk that keeps many more of them must find
  // the same map changes, and every change the merged walk gives as structured must be one it
  // gives too (a merge only makes a path unstructured, it never makes up a decision).
  void checkMerges(std::uint16_t id) {
    const auto listedStill = std::ranges::find(MergeStillMerges, id, &StillMerging::script);
    const bool stillExpected = listedStill != MergeStillMerges.end();
    const std::size_t merges = summarized_->merges.at(id);
    CHECK_MESSAGE((!stillExpected || merges != 0), "script ", id,
                  " is in MergeStillMerges but no longer merges");
    if (merges == 0) {
      return;
    }
    if (const auto excepted = std::ranges::find(MergeExceptions, id, &MergeException::script);
        excepted != MergeExceptions.end()) {
      MESSAGE("script ", id, ": not compared by the merge check: ", excepted->reason);
      return;
    }
    compareWithManyPaths(id, stillExpected ? &*listedStill : nullptr);
  }

  void compareWithManyPaths(std::uint16_t id, const StillMerging* listed) {
    script::WalkMonitor monitor;
    monitor.deadline = std::chrono::steady_clock::now() + budget_;
    const auto many = changesOf(id, walked_->at(id), *lookup_,
                                {.knownTriggers = {},
                                 .othersClear = false,
                                 .maximumPaths = LargeMaximumPaths,
                                 .maximumRoutineWalks = script::DefaultMaximumRoutineWalks,
                                 .monitor = &monitor});
    if (monitor.stopped) {
      ++tally_.mergeUnfinished;
      MESSAGE("script ", id, ": the walk with ", LargeMaximumPaths, " paths did not finish in ",
              budget_.count(), " min");
      return;
    }
    tally_.stillMerging += monitor.merges != 0 && listed == nullptr ? 1 : 0;
    if (listed != nullptr) {
      CHECK_MESSAGE(monitor.merges != 0, "script ", id,
                    " is in MergeStillMerges but no longer merges"
                    " with ",
                    LargeMaximumPaths, " paths");
      MESSAGE("script ", id, ": still merges, as listed: ", listed->reason);
    }
    const std::vector<script::MapChange>& mine = summarized_->changes.at(id);
    const auto madeUp =
        static_cast<std::size_t>(std::ranges::count_if(mine, [&](const script::MapChange& change) {
          return !change.path.guard.unstructured && !std::ranges::contains(many, change);
        }));
    const bool same = keysOf(mine) == keysOf(many);
    tally_.mergeDifferentChanges += same ? 0 : 1;
    tally_.madeUpGuards += madeUp;
    MESSAGE("script ", id, ": ", summarized_->merges.at(id), " merges; with ", LargeMaximumPaths,
            " paths ", monitor.merges, " merges, same map changes ", same,
            ", structured guards not found with them ", madeUp);
  }

  // The full walk, under the budget; for a script it does not finish, walks that summarize later
  // (FallbackRoutineWalks) must give what the summarized walk gives, guards and all.
  void checkFullWalk(std::uint16_t id) {
    const std::vector<script::MapChange>& mine = summarized_->changes.at(id);
    script::WalkMonitor monitor;
    const auto start = std::chrono::steady_clock::now();
    monitor.deadline = start + budget_;
    const auto full = changesOf(id, walked_->at(id), *lookup_,
                                walkOptions(std::numeric_limits<std::size_t>::max(), monitor));
    if (!monitor.stopped) {
      const bool sameChanges = keysOf(mine) == keysOf(full);
      const bool sameGuards = mine == full;
      tally_.differentChanges += sameChanges ? 0 : 1;
      tally_.differentGuards += sameGuards ? 0 : 1;
      MESSAGE("script ", id, ": the full walk took ", millisecondsSince(start), " ms, ",
              full.size(), " map changes, ", monitor.merges, " merges; same map changes ",
              sameChanges, ", same guards ", sameGuards);
      return;
    }
    MESSAGE("script ", id, ": the full walk did not finish in ", budget_.count(), " min");
    (provenByFallback(id) ? tally_.byFallback : tally_.unproven).push_back(id);
  }

  bool provenByFallback(std::uint16_t id) {
    bool proven = true;
    for (const std::size_t walks : FallbackRoutineWalks) {
      script::WalkMonitor fallback;
      const auto fallbackStart = std::chrono::steady_clock::now();
      fallback.deadline = fallbackStart + budget_;
      const auto changes = changesOf(id, walked_->at(id), *lookup_, walkOptions(walks, fallback));
      const bool same = !fallback.stopped && changes == summarized_->changes.at(id);
      MESSAGE("script ", id, ": the walk that summarizes after ", walks, " walks took ",
              millisecondsSince(fallbackStart), " ms, finished ", !fallback.stopped,
              ", same guards ", same);
      proven = proven && same;
    }
    return proven;
  }

  const std::map<std::uint16_t, Walked>* walked_;
  const script::ScriptLookup* lookup_;
  const SummarizedWalks* summarized_;
  std::chrono::minutes budget_;
  ProofTally tally_;
};

void checkTally(const ProofTally& tally) {
  MESSAGE("in a section's flow and not found: ", tally.notFound,
          "; reached only from shadowed sections: ", tally.shadowed);
  MESSAGE("merge check: ", tally.mergeUnfinished, " did not finish with ", LargeMaximumPaths,
          " paths, ", tally.stillMerging, " not in MergeStillMerges still merge with them");
  MESSAGE("proven by fallback: ", tally.byFallback.size(), " (", listOf(tally.byFallback), ")");
  MESSAGE("not proven: ", tally.unproven.size(), " (", listOf(tally.unproven), ")");
  CHECK(tally.notFound == 0);
  // A script the larger walk cannot settle is not compared at all: it goes in MergeExceptions with
  // its reason.
  CHECK(tally.mergeUnfinished == 0);
  CHECK(tally.stillMerging == 0);
  CHECK(tally.mergeDifferentChanges == 0);
  CHECK(tally.madeUpGuards == 0);
  CHECK(tally.differentChanges == 0);
  CHECK(tally.differentGuards == 0);
  CHECK(tally.unproven.empty());
}

} // namespace

TEST_CASE(
    "the user's disc: a walk that summarizes routines finds the map changes of the full walk") {
  const auto scriptsText = variable(ProofVariable);
  const auto discPath = dwe::test_support::userDisc();
  if (!scriptsText || !discPath) {
    MESSAGE("DWE_WALK_PROOF or DWE_DISC is not set: skipping the proof of the summarized walk");
    return;
  }
  std::map<std::uint16_t, Walked> walked;
  loadScripts(*discPath, walked);
  const script::ScriptLookup lookup = lookupOf(walked);

  const std::chrono::minutes budget = variable(LongVariable) ? LongBudget : Budget;
  const std::set<std::uint16_t> compared = scriptsIn(*scriptsText, walked.size());
  MESSAGE("comparing ", compared.size(), " scripts with the full walk, budget ", budget.count(),
          " min per script");

  const SummarizedWalks summarized = summarizeAll(walked, lookup);

  // The map changes of script 124 that no flow takes: the ones after the tests of trigger 221 that
  // a path into them knows set.
  if (compared.contains(DeadWarpsScript)) {
    checkDeadWarpsTests(walked, lookup);
  }

  ScriptProof proof{walked, lookup, summarized, budget};
  for (const std::uint16_t id : compared) {
    proof.prove(id);
  }
  checkTally(proof.tally());
}
