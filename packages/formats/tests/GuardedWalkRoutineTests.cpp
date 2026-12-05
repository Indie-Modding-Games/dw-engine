#include <CoreYaml.hpp>
#include <ScriptDisassembly.hpp>
#include <ScriptGuardedWalk.hpp>
#include <ScriptListing.hpp>
#include <ScriptStructuring.hpp>
#include <ScriptWarps.hpp>
#include <ScriptYaml.hpp>
#include <TestSupportScriptWarpFixtures.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <ostream>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "GuardedWalkFixture.hpp"
#include "schema_check.hpp"
#include "script/RoutineWrites.hpp"
#include "script/ScriptMapChanges.hpp"
#include "script_builder.hpp"

using dwe::formats::script::findMapChanges;
using dwe::formats::script::MapChange;
using dwe::formats::script::RecursionTerm;
using dwe::formats::script::WalkMonitor;
using dwe::formats::script::WalkOptions;
using script_fixtures::ScriptBuilder;

namespace {

using guarded_walk_fixture::branchOf;
using guarded_walk_fixture::changesOfAlone;
using guarded_walk_fixture::CodeStart;
using guarded_walk_fixture::endSection;
using guarded_walk_fixture::ifTriggerElseGoto;
using guarded_walk_fixture::lookupOf;
using guarded_walk_fixture::onlyMapNamed;
using guarded_walk_fixture::prepare;
using guarded_walk_fixture::Prepared;
using guarded_walk_fixture::Section;
using guarded_walk_fixture::setScript;
using guarded_walk_fixture::setTrigger;
using guarded_walk_fixture::warpTo;
using guarded_walk_fixture::withMapHead;
using yaml_check::checkedYaml;

} // namespace

TEST_CASE(
    "a routine summarized after it was walked too often gives what walking it in full gives") {
  constexpr unsigned Subroutine = CodeStart + 18;
  constexpr unsigned WarpAt = Subroutine + 14;
  constexpr unsigned Trigger = 7;
  ScriptBuilder script{{{Section, CodeStart}}};
  script.u8({0x13, 0x00}).u16(Subroutine); // 8 jump_and_link
  script.u8({0x13, 0x00}).u16(Subroutine); // 12 jump_and_link: a second walk, the same knowledge
  setTrigger(script, Trigger);             // 16
  script.u8({0x13, 0x00}).u16(Subroutine); // 20 jump_and_link: the trigger is known now
  endSection(script);                      // 24
  ifTriggerElseGoto(script, Trigger, true, WarpAt); // 26: the subroutine
  script.u8({0x15, 0x00});                          // 38 jump_return
  warpTo(script, 3, 0);                             // 40
  const std::map<std::uint16_t, Prepared> scripts{{1, prepare(script)}};
  const WalkOptions full{.knownTriggers = {},
                         .othersClear = false,
                         .maximumPaths = WalkOptions{}.maximumPaths,
                         .maximumRoutineWalks = std::numeric_limits<std::size_t>::max()};
  const WalkOptions summarized{.knownTriggers = {},
                               .othersClear = false,
                               .maximumPaths = WalkOptions{}.maximumPaths,
                               .maximumRoutineWalks = 1};
  const auto walked = findMapChanges(1, Section, lookupOf(scripts), full);
  CHECK(walked.size() == 3);
  CHECK(findMapChanges(1, Section, lookupOf(scripts), summarized) == walked);
  CHECK(findMapChanges(1, Section, lookupOf(scripts)) == walked);
  // The third call knows the trigger, so its map change has no decision of its own and keeps the
  // effect.
  const auto known = std::ranges::find_if(
      walked, [](const MapChange& change) { return !change.path.effects.empty(); });
  REQUIRE(known != walked.end());
  CHECK(known->path.guard.terms.size() == 2);
}

TEST_CASE(
    "routines that call themselves are summarized once each, not walked again on every call") {
  // A chain of routines; each may call itself, which the recursion check cuts, and calls the next
  // one twice. A summary that a cut made unusable again would walk the last routine about 2^Depth
  // times; kept, there is one for each routine and each thing the paths into it know, at most Depth
  // of them per routine. The map change's path crosses every routine's decision on every call,
  // about 2^Depth terms, as a full walk gives too, which keeps the chain short.
  constexpr unsigned Depth = 12;
  constexpr unsigned FirstRoutine = CodeStart + 14;
  constexpr unsigned RoutineSize = 26;
  constexpr unsigned FirstTrigger = 100;
  constexpr auto Budget = std::chrono::seconds{60};
  ScriptBuilder script{{{Section, CodeStart}}};
  script.u8({0x13, 0x00}).u16(FirstRoutine); // 8 jump_and_link
  script.u8({0x13, 0x00}).u16(FirstRoutine); // 12 jump_and_link: a second walk
  warpTo(script, 3, 0);                      // 16: reached only through the routines' returns
  endSection(script);                        // 20
  for (unsigned depth = 0; depth + 1 < Depth; ++depth) {
    const unsigned at = FirstRoutine + (depth * RoutineSize);
    const unsigned next = at + RoutineSize;
    ifTriggerElseGoto(script, FirstTrigger + depth, true, at + 16); // +0
    script.u8({0x13, 0x00}).u16(at);                                // +12 jump_and_link: itself
    script.u8({0x13, 0x00}).u16(next);                              // +16 jump_and_link
    script.u8({0x13, 0x00}).u16(next);                              // +20 jump_and_link
    script.u8({0x15, 0x00});                                        // +24 jump_return
  }
  script.u8({0x15, 0x00}); // the last routine: jump_return
  const std::map<std::uint16_t, Prepared> scripts{{1, prepare(script)}};
  WalkMonitor monitor{.deadline = std::chrono::steady_clock::now() + Budget,
                      .stopped = false,
                      .merges = 0,
                      .summarizedCalls = 0,
                      .summaryWalks = 0,
                      .recursionCuts = 0};
  const auto changes = findMapChanges(1, Section, lookupOf(scripts),
                                      {.knownTriggers = {},
                                       .othersClear = false,
                                       .maximumPaths = WalkOptions{}.maximumPaths,
                                       .maximumRoutineWalks = 1,
                                       .monitor = &monitor});
  CHECK_FALSE(monitor.stopped);
  CHECK(monitor.summaryWalks <= Depth * Depth);
  REQUIRE_FALSE(changes.empty());
  CHECK(std::ranges::all_of(changes, [](const MapChange& change) { return change.screen == 3; }));
}

TEST_CASE(
    "a decision whose arm calls the routine again leaves a recursion term, not one arm alone") {
  constexpr unsigned Routine = CodeStart + 6;
  constexpr unsigned After = Routine + 16;
  constexpr unsigned Trigger = 9;
  ScriptBuilder script{{{Section, CodeStart}}};
  script.u8({0x13, 0x00}).u16(Routine);            // 8 jump_and_link
  endSection(script);                              // 12
  ifTriggerElseGoto(script, Trigger, true, After); // 14: the routine
  script.u8({0x13, 0x00}).u16(Routine);            // 26 jump_and_link: itself
  warpTo(script, 3, 0);                            // 30
  script.u8({0x15, 0x00});                         // 34 jump_return
  const auto changes = changesOfAlone(script);
  REQUIRE(changes.size() == 2);
  // The arm that skips the call, as before; and the arm that calls the routine again, which goes on
  // after the call.
  const auto skipped = std::ranges::find_if(
      changes, [](const MapChange& change) { return change.path.guard.terms.size() == 1; });
  const auto recursed = std::ranges::find_if(
      changes, [](const MapChange& change) { return change.path.guard.terms.size() == 2; });
  REQUIRE(skipped != changes.end());
  REQUIRE(recursed != changes.end());
  CHECK_FALSE(branchOf(skipped->path.guard.terms[0]).holds);
  CHECK(branchOf(recursed->path.guard.terms[0]).holds);
  const auto* recursion = std::get_if<RecursionTerm>(&recursed->path.guard.terms[1].decision);
  REQUIRE(recursion != nullptr);
  CHECK(recursion->routine.script == 1);
  // After the recursion the path knows no trigger, not even the one it tested.
  CHECK(recursed->path.state.empty());
}

TEST_CASE("a map change after a routine calls itself, not as its last instruction, is found") {
  constexpr unsigned Routine = CodeStart + 6;
  ScriptBuilder script{{{Section, CodeStart}}};
  script.u8({0x13, 0x00}).u16(Routine); // 8 jump_and_link
  endSection(script);                   // 12
  script.u8({0x13, 0x00}).u16(Routine); // 14: the routine: jump_and_link to itself
  warpTo(script, 4, 1);                 // 18
  script.u8({0x15, 0x00});              // 22 jump_return
  const auto changes = changesOfAlone(script);
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].screen == 4);
  REQUIRE(changes[0].path.guard.terms.size() == 1);
  CHECK(std::holds_alternative<RecursionTerm>(changes[0].path.guard.terms[0].decision));
}

TEST_CASE(
    "a section whose id an earlier entry of the table has is never walked, as the game takes the first") {
  constexpr std::uint16_t Map = 5;
  constexpr std::uint16_t MapScript = 1;
  constexpr std::uint16_t StepSection = 51;
  ScriptBuilder mapHead{{{Map, CodeStart}}};
  setScript(mapHead, MapScript, Map); // 8
  endSection(mapHead);                // 14
  // Two entries for section 51, as scripts 4 and 52 of the disc have: the first runs, the second
  // never does.
  ScriptBuilder mapScript{{{StepSection, 12}, {StepSection, 16}}};
  warpTo(mapScript, 6, 1); // 12
  warpTo(mapScript, 7, 2); // 16
  const Prepared prepared = prepare(mapScript);
  CHECK(prepared.listing.runnableSections() ==
        std::vector<dwe::formats::script::ListingSection>{{.id = StepSection, .entry = 12}});
  const std::map<std::uint16_t, Prepared> scripts{
      {dwe::formats::script::MapHeadScript, prepare(mapHead)}, {MapScript, prepared}};
  const auto changes = findMapChanges(MapScript, StepSection, lookupOf(scripts));
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].screen == 6);
  const auto found = dwe::formats::script::findScriptWarps(lookupOf(scripts));
  REQUIRE(found.warps.size() == 1);
  CHECK(found.warps[0].change.screen == 6);
}

TEST_CASE(
    "the map changes of a map's script are found on the maps MAPHEAD loads it on, by what runs them") {
  using dwe::formats::script::WarpVia;
  constexpr std::uint16_t Map = 5;
  constexpr std::uint16_t Global = 0x40;
  constexpr std::uint16_t StepSection = 51;
  constexpr std::uint16_t MapScript = 1;
  ScriptBuilder mapHead{{{Map, 16}, {dwe::formats::script::NewGameSection, 24}, {Global, 32}}};
  setScript(mapHead, MapScript, Map);                                  // 16
  endSection(mapHead);                                                 // 22
  setScript(mapHead, MapScript, dwe::formats::script::NewGameSection); // 24
  endSection(mapHead);                                                 // 30
  warpTo(mapHead, 7, 0);                                               // 32
  ScriptBuilder mapScript{{{StepSection, 12}, {dwe::formats::script::EnterSection, 16}}};
  warpTo(mapScript, 6, 2);  // 12
  setTrigger(mapScript, 9); // 16
  endSection(mapScript);    // 20
  const auto scripts = withMapHead(mapHead, MapScript, mapScript);
  const auto found = dwe::formats::script::findScriptWarps(lookupOf(scripts));
  CHECK(found.otherMapHeadSections == std::vector<std::uint16_t>{Global});
  REQUIRE(found.warps.size() == 2);
  CHECK(found.warps[0].map == Map);
  CHECK(found.warps[0].via == WarpVia::Step);
  CHECK(found.warps[0].section == StepSection);
  CHECK(found.warps[0].script == MapScript);
  CHECK(found.warps[0].change.screen == 6);
  CHECK(found.warps[0].change.exit == 2);
  CHECK(found.warps[1].map == dwe::formats::script::NewGameSection);

  const auto triggers = dwe::formats::script::findNewGameTriggers(lookupOf(scripts));
  REQUIRE(triggers.has_value());
  const auto newGame = triggers.value_or(dwe::formats::script::NewGameTriggers{});
  CHECK(newGame.map == dwe::formats::script::NewGameSection);
  CHECK(newGame.script == MapScript);
  CHECK(newGame.set == std::vector<std::uint16_t>{9});
  CHECK(newGame.agreed);
  CHECK(newGame.unknown == std::vector<std::uint16_t>{0x203, 0x211});
  const dwe::formats::script::MapName mapName = onlyMapNamed(Map, "room01");
  const auto document = dwe::formats::script::scriptWarpsToYaml(found, lookupOf(scripts), mapName);
  const std::string yaml = checkedYaml(document, "script_warps");
  CHECK(yaml.starts_with(
      "warps:\n- map: room01\n  via: step\n  section: 51\n  to:\n    screen: 6\n    exit: 2\n"));
  CHECK(yaml.contains("source:\n    script: 1\n    section: 51\n    offset: 12\n"));
  const auto storyDocument = dwe::formats::script::newGameTriggersToYaml(newGame, mapName);
  CHECK(dwe::formats::test::checkAgainstSchema(storyDocument, "new_game_story").empty());
  const auto story = dwe::core::emitYaml(storyDocument);
  REQUIRE(story.has_value());
  CHECK(*story == "map: 204\nscript: 1\ntriggers_set:\n- 9\ntriggers_unknown:\n- 515\n- 529\n");
  CHECK(dwe::formats::script::warpViaOf(80) == WarpVia::Confirm);
  CHECK(dwe::formats::script::warpViaOf(dwe::formats::script::EnterSection) == WarpVia::Enter);
  CHECK(dwe::formats::script::warpViaOf(3) == WarpVia::Other);
}
