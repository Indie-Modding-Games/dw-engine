#include <CoreCollisionTriggers.hpp>
#include <ScriptWarps.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "listing_vocabulary.hpp"
#include "script/RoutineWrites.hpp"
#include "script/WarpWalk.hpp"

namespace dwe::formats::script {

namespace {

constexpr std::string_view RoutineOperand = "routine";
// The comparison of the money test of a transport pick: MONEY must reach the cost (CompareNames:
// ge).
constexpr std::int32_t AtLeastComparison = 2;

bool callsTransport(const ListingInstruction& instruction) {
  return instruction.op == CallRoutineOp &&
         instruction.argument(RoutineOperand) == TransportRoutine;
}

// The listing's IF entry for a test the game code makes: a trigger set, or MONEY at least an
// amount.
Condition triggerSetTest(std::uint16_t trigger) {
  return {
      .code = vocabulary::entryCode(ConditionTest::Trigger, 0, Combine::Replace),
      .test = ConditionTest::Trigger,
      .combine = Combine::Replace,
      .arguments = {Argument{.name = "trigger", .kind = ArgumentKind::Trigger, .value = trigger}},
      .species = {}};
}

Condition moneyAtLeastTest(std::uint32_t amount) {
  return {.code = vocabulary::entryCode(ConditionTest::Money, 0, Combine::Replace),
          .test = ConditionTest::Money,
          .combine = Combine::Replace,
          .arguments = {Argument{.name = vocabulary::CompareKey,
                                 .kind = ArgumentKind::U8,
                                 .value = AtLeastComparison},
                        Argument{.name = "value",
                                 .kind = ArgumentKind::S32,
                                 .value = static_cast<std::int32_t>(amount)}},
          .species = {}};
}

// The transport menu's picks a call that opens it makes: one per entry of the table, each behind
// the entry's trigger (birdraFillTargetList lists it), its cost (it must be affordable) and the
// player's pick of it.
std::vector<std::pair<MapChange, TransportPick>>
transportPicks(const GuardedInstruction& call, std::span<const TransportDestination> table) {
  std::vector<std::pair<MapChange, TransportPick>> picks;
  for (std::size_t entry = 0; entry < table.size(); ++entry) {
    const TransportDestination& destination = table[entry];
    GuardedInstruction path = call;
    path.guard.terms.push_back(
        {.decision = BranchTerm{
             .place = call.place, .tests = {triggerSetTest(destination.trigger)}, .holds = true}});
    path.guard.terms.push_back(
        {.decision = BranchTerm{
             .place = call.place, .tests = {moneyAtLeastTest(destination.cost)}, .holds = true}});
    path.guard.terms.push_back(
        {.decision = ChoiceTerm{.place = call.place, .arm = entry, .selection = true}});
    picks.emplace_back(
        MapChange{.path = std::move(path),
                  .screen = destination.map,
                  .exit = destination.exit,
                  .arrivalSection = std::nullopt,
                  .screenVariable = std::nullopt},
        TransportPick{.entry = static_cast<std::uint8_t>(entry), .cost = destination.cost});
  }
  return picks;
}

// The map changes of every section of a script the game can run, by section, walked once per
// script.
class SectionChanges {
public:
  using Sections = std::vector<std::pair<std::uint16_t, std::vector<MapChange>>>;

  SectionChanges(const ScriptLookup& lookup, std::span<const TransportDestination> transport)
      : lookup_(&lookup), transport_(transport) {}

  // The transport pick of a section's change, by its index among the section's changes.
  [[nodiscard]] std::optional<TransportPick> pickOf(std::uint16_t script, std::uint16_t section,
                                                    std::size_t change) const {
    const auto found = picks_.find({script, section});
    if (found == picks_.end()) {
      return std::nullopt;
    }
    const auto pick =
        std::ranges::find(found->second, change, &std::pair<std::size_t, TransportPick>::first);
    return pick != found->second.end() ? std::optional{pick->second} : std::nullopt;
  }

  const Sections& of(std::uint16_t script) {
    const auto cached = cache_.find(script);
    if (cached != cache_.end()) {
      return cached->second;
    }
    auto& sections = cache_[script];
    const auto code = (*lookup_)(script);
    if (code && code->listing != nullptr) {
      for (const ListingSection& section : code->listing->runnableSections()) {
        sections.emplace_back(section.id, changesOf(script, section.id));
      }
    }
    return sections;
  }

private:
  // A section's map changes, then those of the transport picks of its calls to the menu.
  std::vector<MapChange> changesOf(std::uint16_t script, std::uint16_t section) {
    auto found = findMapChanges(script, section, *lookup_);
    for (const GuardedInstruction& call : walkSection(script, section, *lookup_, &callsTransport)) {
      for (auto& [change, pick] : transportPicks(call, transport_)) {
        found.emplace_back(std::move(change));
        picks_[{script, section}].emplace_back(found.size() - 1, pick);
      }
    }
    return found;
  }

  const ScriptLookup* lookup_;
  std::span<const TransportDestination> transport_;
  std::map<std::uint16_t, Sections> cache_;
  std::map<std::pair<std::uint16_t, std::uint16_t>,
           std::vector<std::pair<std::size_t, TransportPick>>>
      picks_;
};

// The warps of the script a MAPHEAD section loads: every change of each of its sections.
void addLoadedWarps(ScriptWarps& result, SectionChanges& changes, const ScriptWarpSources& sources,
                    const GuardedInstruction& found, const warp_walk::Load& load) {
  for (const auto& [scriptSection, sectionChanges] : changes.of(load.script)) {
    WarpVia via = warpViaOf(scriptSection);
    if (via == WarpVia::Other && sources.talks && sources.talks(load.map, scriptSection)) {
      via = WarpVia::Talk;
    }
    for (std::size_t index = 0; index < sectionChanges.size(); ++index) {
      result.warps.push_back({.map = load.map,
                              .via = via,
                              .section = scriptSection,
                              .script = load.script,
                              .scriptGuard = found.guard,
                              .change = sectionChanges[index],
                              .transport = changes.pickOf(load.script, scriptSection, index)});
    }
  }
}

void addMapHeadWarps(ScriptWarps& result, const ScriptLookup& lookup, std::uint16_t section) {
  for (MapChange& change : findMapChanges(MapHeadScript, section, lookup)) {
    result.warps.push_back({.map = section,
                            .via = WarpVia::Enter,
                            .section = section,
                            .script = MapHeadScript,
                            .scriptGuard = {},
                            .change = std::move(change),
                            .transport = std::nullopt});
  }
}

} // namespace

WarpVia warpViaOf(std::uint16_t section) {
  if (section == EnterSection) {
    return WarpVia::Enter;
  }
  if (section >= core::collision::FirstStepTrigger &&
      section < core::collision::FirstConfirmTrigger) {
    return WarpVia::Step;
  }
  if (section >= core::collision::FirstConfirmTrigger &&
      section < core::collision::FirstWarpTrigger) {
    return WarpVia::Confirm;
  }
  return WarpVia::Other;
}

ScriptWarps findScriptWarps(const ScriptLookup& lookup, const ScriptWarpSources& sources) {
  ScriptWarps result;
  const auto mapHead = lookup(MapHeadScript);
  if (!mapHead || mapHead->listing == nullptr) {
    return result;
  }
  SectionChanges changes{lookup, sources.transport};
  for (const ListingSection& section : mapHead->listing->runnableSections()) {
    const auto loads = walkSection(MapHeadScript, section.id, lookup, &warp_walk::loadsScript);
    if (loads.empty()) {
      result.otherMapHeadSections.push_back(section.id);
      continue;
    }
    addMapHeadWarps(result, lookup, section.id);
    for (const GuardedInstruction& found : loads) {
      if (const auto load = warp_walk::loadOf(lookup, found)) {
        addLoadedWarps(result, changes, sources, found, *load);
      }
    }
  }
  std::ranges::stable_sort(result.warps, [](const ScriptWarp& a, const ScriptWarp& b) {
    return std::pair{a.map, a.section} < std::pair{b.map, b.section};
  });
  return result;
}

} // namespace dwe::formats::script
