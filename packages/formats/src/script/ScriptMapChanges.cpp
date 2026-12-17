#include "script/ScriptMapChanges.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string_view>
#include <utility>

namespace dwe::formats::script {

namespace {

constexpr std::string_view WarpToOp = "warp_to";
// The extended dialect's 16-bit twin, whose screen can name a map past 255 (a pack's).
constexpr std::string_view WideWarpToOp = "warp_to_wide";
constexpr std::string_view ScreenOperand = "screen";
constexpr std::string_view ExitOperand = "exit";
constexpr std::string_view SectionOperand = "section";
constexpr std::string_view ChangeVariableOperand = "pstat";

template <typename T>
std::vector<T> commonStart(const std::vector<T>& a, const std::vector<T>& b) {
  const auto [end, unused] = std::ranges::mismatch(a, b);
  return {a.begin(), end};
}

} // namespace

std::vector<GuardedInstruction> mergeCrowdedPaths(std::vector<GuardedInstruction> paths,
                                                  std::size_t maximumPaths) {
  using Place = std::pair<std::uint16_t, std::size_t>;
  const auto placeOf = [](const GuardedInstruction& path) {
    return Place{path.place.script, path.place.instruction};
  };
  std::map<Place, std::size_t> counts;
  for (const GuardedInstruction& path : paths) {
    ++counts[placeOf(path)];
  }
  std::map<Place, std::size_t> merged;
  std::vector<GuardedInstruction> out;
  for (GuardedInstruction& path : paths) {
    if (counts[placeOf(path)] <= maximumPaths) {
      out.push_back(std::move(path));
      continue;
    }
    const auto [found, first] = merged.try_emplace(placeOf(path), out.size());
    if (first) {
      path.guard.unstructured = true;
      out.push_back(std::move(path));
      continue;
    }
    GuardedInstruction& into = out[found->second];
    into.guard.terms = commonStart(into.guard.terms, path.guard.terms);
    into.effects = commonStart(into.effects, path.effects);
    std::erase_if(into.state, [&](const TriggerEffect& known) {
      return std::ranges::find(path.state, known) == path.state.end();
    });
  }
  return out;
}

std::vector<MapChange> findMapChanges(std::uint16_t script, std::uint16_t section,
                                      const ScriptLookup& lookup, const WalkOptions& options) {
  const InstructionFilter isMapChange = [](const ListingInstruction& instruction) {
    return instruction.role == FlowRole::MapChange;
  };
  std::vector<MapChange> changes;
  for (GuardedInstruction& path : mergeCrowdedPaths(
           walkSection(script, section, lookup, isMapChange, options), options.maximumPaths)) {
    // The walk reports only instructions of scripts the lookup found.
    const auto code = lookup(path.place.script);
    if (!code) {
      continue;
    }
    const ListingInstruction& instruction = code->listing->instructions[path.place.instruction];
    MapChange change{.path = std::move(path),
                     .screen = std::nullopt,
                     .exit = std::nullopt,
                     .arrivalSection = std::nullopt,
                     .screenVariable = std::nullopt};
    if (instruction.op == WarpToOp || instruction.op == WideWarpToOp) {
      change.screen = instruction.argument(ScreenOperand);
      change.exit = instruction.argument(ExitOperand);
      change.arrivalSection = instruction.argument(SectionOperand);
    } else {
      change.screenVariable = instruction.argument(ChangeVariableOperand);
    }
    changes.push_back(std::move(change));
  }
  return changes;
}

} // namespace dwe::formats::script
