#include <ScriptWarps.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "script/WarpWalk.hpp"

namespace dwe::formats::script {

namespace {

using warp_walk::instructionAt;

constexpr std::string_view SpawnOp = "set_digimon";
constexpr std::string_view SpeciesOperand = "digimon";
constexpr std::string_view SlotOperand = "slot";
constexpr std::string_view AutotalkOperand = "autotalk";

// The instructions that write a variable (disassembly.cpp: the ops with a pstat operand that store
// into it). store_date is not one: it writes the clock once, before the tests, and the state keeps
// it.
constexpr std::array<std::string_view, 8> VariableWriteOps = {
    "set_pstat",          "add_to_pstat", "reduce_pstat",           "store_map_id",
    "store_digimon_type", "store_random", "add_minutes_to_date_at", "add_minutes_to_date_at_2"};
constexpr std::string_view SpawnVariableOperand = "pstat";
constexpr std::string_view TriggerOperand = "trigger";

bool spawnsNpc(const ListingInstruction& instruction) {
  return instruction.op == SpawnOp;
}

bool writesVariable(const ListingInstruction& instruction) {
  return std::ranges::contains(VariableWriteOps, instruction.op);
}

// The variable or trigger number a test reads.
std::optional<std::int32_t> testedNumber(const Condition& test) {
  const std::string_view name =
      test.test == ConditionTest::Pstat ? SpawnVariableOperand : TriggerOperand;
  for (const Argument& argument : test.arguments) {
    if (argument.name == name) {
      return argument.value;
    }
  }
  return std::nullopt;
}

// The variable a test reads when the section writes it.
std::optional<std::uint16_t> writtenVariableOf(const Condition& test,
                                               std::span<const std::uint16_t> written) {
  const auto number = testedNumber(test);
  if (test.test != ConditionTest::Pstat || !number ||
      !std::ranges::contains(written, static_cast<std::uint16_t>(*number))) {
    return std::nullopt;
  }
  return static_cast<std::uint16_t>(*number);
}

// A decision whose tests read the same thing wherever the path meets them: only triggers (the walk
// resolves those the path writes itself) and variables the section does not write.
bool stableDecision(const BranchTerm& term, std::span<const std::uint16_t> written) {
  return std::ranges::all_of(term.tests, [&](const Condition& test) {
    if (test.test == ConditionTest::Trigger) {
      return true;
    }
    const auto number = testedNumber(test);
    return test.test == ConditionTest::Pstat && number &&
           !std::ranges::contains(written, static_cast<std::uint16_t>(*number));
  });
}

bool onlyBranchesAndChoices(const PathGuard& guard) {
  return std::ranges::all_of(guard.terms, [](const GuardTerm& term) {
    return std::holds_alternative<BranchTerm>(term.decision) ||
           std::holds_alternative<ChoiceTerm>(term.decision);
  });
}

// How a decision stands to those a path took before it.
enum class Repeat : std::uint8_t { New, Same, Opposite };

Repeat repeatOf(const BranchTerm& branch, std::span<const GuardTerm> earlier) {
  const auto taken = std::ranges::find_if(earlier, [&](const GuardTerm& other) {
    const auto* before = std::get_if<BranchTerm>(&other.decision);
    return before != nullptr && before->tests == branch.tests;
  });
  if (taken == earlier.end()) {
    return Repeat::New;
  }
  return std::get<BranchTerm>(taken->decision).holds == branch.holds ? Repeat::Same
                                                                     : Repeat::Opposite;
}

// Drops the decisions a path repeats; false when the path takes a decision both ways (it cannot
// run). Paths that may forget a trigger or that go round a loop are kept as they are.
bool dropRepeatedDecisions(PathGuard& guard, std::span<const std::uint16_t> written) {
  if (guard.unstructured || !onlyBranchesAndChoices(guard)) {
    return true;
  }
  std::vector<GuardTerm> kept;
  for (GuardTerm& term : guard.terms) {
    const auto* branch = std::get_if<BranchTerm>(&term.decision);
    const Repeat repeat = branch != nullptr && stableDecision(*branch, written)
                              ? repeatOf(*branch, kept)
                              : Repeat::New;
    if (repeat == Repeat::Opposite) {
      return false;
    }
    if (repeat == Repeat::New) {
      kept.push_back(std::move(term));
    }
  }
  guard.terms = std::move(kept);
  return true;
}

// Two paths to the same spawn that differ only in one decision, taken one way by each: the spawn
// does not depend on it. Gives the index of that decision.
std::optional<std::size_t> onlyDifference(const PathGuard& left, const PathGuard& right) {
  if (left.unstructured != right.unstructured || left.terms.size() != right.terms.size()) {
    return std::nullopt;
  }
  std::optional<std::size_t> found;
  for (std::size_t index = 0; index < left.terms.size(); ++index) {
    if (left.terms[index] == right.terms[index]) {
      continue;
    }
    const auto* one = std::get_if<BranchTerm>(&left.terms[index].decision);
    const auto* other = std::get_if<BranchTerm>(&right.terms[index].decision);
    if (found || one == nullptr || other == nullptr || one->tests != other->tests ||
        one->holds == other->holds) {
      return std::nullopt;
    }
    found = index;
  }
  return found;
}

bool sameSpawn(const MapHeadSpawn& left, const MapHeadSpawn& right) {
  return left.map == right.map && left.slot == right.slot && left.species == right.species &&
         left.autotalk == right.autotalk && left.place == right.place;
}

// How a spawn folds into an earlier one: not at all, as a duplicate, or by dropping the one
// decision their guards take each way from the earlier one's guard.
enum class Fold : std::uint8_t { None, Duplicate, Merged };

Fold foldInto(MapHeadSpawn& first, const MapHeadSpawn& second) {
  if (!sameSpawn(first, second)) {
    return Fold::None;
  }
  if (first.guard == second.guard) {
    return Fold::Duplicate;
  }
  const auto index = onlyDifference(first.guard, second.guard);
  if (!index) {
    return Fold::None;
  }
  first.guard.terms.erase(first.guard.terms.begin() + static_cast<std::ptrdiff_t>(*index));
  return Fold::Merged;
}

// Folds the spawns after `first` into it; true when it folded any.
bool foldAfter(std::vector<MapHeadSpawn>& spawns, std::size_t first) {
  bool folded = false;
  for (std::size_t second = first + 1; second < spawns.size();) {
    const Fold fold = foldInto(spawns[first], spawns[second]);
    if (fold == Fold::None) {
      ++second;
      continue;
    }
    spawns.erase(spawns.begin() + static_cast<std::ptrdiff_t>(second));
    folded = true;
    if (fold == Fold::Merged) {
      second = first + 1;
    }
  }
  return folded;
}

void foldSpawns(std::vector<MapHeadSpawn>& spawns) {
  for (bool folded = true; folded;) {
    folded = false;
    for (std::size_t first = 0; first < spawns.size(); ++first) {
      folded = foldAfter(spawns, first) || folded;
    }
  }
}

// The variables the section writes that the spawn's guard tests.
void addSectionWrites(MapHeadSpawn& spawn, std::span<const std::uint16_t> written) {
  for (const GuardTerm& term : spawn.guard.terms) {
    const auto* branch = std::get_if<BranchTerm>(&term.decision);
    if (branch == nullptr) {
      continue;
    }
    for (const Condition& test : branch->tests) {
      const auto variable = writtenVariableOf(test, written);
      if (variable && !std::ranges::contains(spawn.sectionWrites, *variable)) {
        spawn.sectionWrites.push_back(*variable);
      }
    }
  }
  std::ranges::sort(spawn.sectionWrites);
}

// The spawns of one section, with fewer and shorter guards that hold on the same facts.
void simplifySpawns(std::vector<MapHeadSpawn>& spawns, std::span<const std::uint16_t> written) {
  std::erase_if(spawns,
                [&](MapHeadSpawn& spawn) { return !dropRepeatedDecisions(spawn.guard, written); });
  foldSpawns(spawns);
  for (MapHeadSpawn& spawn : spawns) {
    addSectionWrites(spawn, written);
  }
}

std::optional<warp_walk::Load> firstLoad(const ScriptLookup& lookup, std::uint16_t section) {
  for (const GuardedInstruction& found :
       walkSection(MapHeadScript, section, lookup, &warp_walk::loadsScript)) {
    if (auto load = warp_walk::loadOf(lookup, found)) {
      return load;
    }
  }
  return std::nullopt;
}

std::vector<std::uint16_t> writtenVariables(const ScriptLookup& lookup, std::uint16_t section) {
  std::vector<std::uint16_t> written;
  for (const GuardedInstruction& found :
       walkSection(MapHeadScript, section, lookup, &writesVariable)) {
    const ListingInstruction* instruction = instructionAt(lookup, found.place);
    const auto variable =
        instruction != nullptr ? instruction->argument(SpawnVariableOperand) : std::nullopt;
    if (variable && !std::ranges::contains(written, static_cast<std::uint16_t>(*variable))) {
      written.push_back(static_cast<std::uint16_t>(*variable));
    }
  }
  return written;
}

std::vector<MapHeadSpawn> sectionSpawns(const ScriptLookup& lookup, std::uint16_t section,
                                        std::uint16_t map) {
  std::vector<MapHeadSpawn> spawns;
  for (GuardedInstruction& found : walkSection(MapHeadScript, section, lookup, &spawnsNpc)) {
    const ListingInstruction* instruction = instructionAt(lookup, found.place);
    const auto species = instruction != nullptr ? instruction->argument(SpeciesOperand)
                                                : std::optional<std::int32_t>{};
    const auto slot =
        instruction != nullptr ? instruction->argument(SlotOperand) : std::optional<std::int32_t>{};
    if (!species || !slot) {
      continue;
    }
    spawns.push_back({.map = map,
                      .section = section,
                      .slot = static_cast<std::uint8_t>(*slot),
                      .species = static_cast<std::uint8_t>(*species),
                      .autotalk = instruction->argument(AutotalkOperand).value_or(0) != 0,
                      .guard = std::move(found.guard),
                      .place = found.place,
                      .sectionWrites = {}});
  }
  return spawns;
}

} // namespace

std::vector<MapHeadSpawn> findMapHeadSpawns(const ScriptLookup& lookup) {
  std::vector<MapHeadSpawn> spawns;
  const auto mapHead = lookup(MapHeadScript);
  if (!mapHead || mapHead->listing == nullptr) {
    return spawns;
  }
  for (const ListingSection& section : mapHead->listing->runnableSections()) {
    const auto load = firstLoad(lookup, section.id);
    if (!load) {
      continue;
    }
    auto found = sectionSpawns(lookup, section.id, load->map);
    simplifySpawns(found, writtenVariables(lookup, section.id));
    std::ranges::move(found, std::back_inserter(spawns));
  }
  return spawns;
}

} // namespace dwe::formats::script
