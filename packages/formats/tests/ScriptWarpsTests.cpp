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

using dwe::formats::script::BranchTerm;
using dwe::formats::script::ChoiceTerm;
using script_fixtures::ScriptBuilder;

namespace {

using guarded_walk_fixture::branchOf;
using guarded_walk_fixture::callRoutine;
using guarded_walk_fixture::CodeStart;
using guarded_walk_fixture::endSection;
using guarded_walk_fixture::enterOnlyScript;
using guarded_walk_fixture::ifTriggerElseGoto;
using guarded_walk_fixture::ifVariableElseGoto;
using guarded_walk_fixture::lookupOf;
using guarded_walk_fixture::onlyMapNamed;
using guarded_walk_fixture::prepare;
using guarded_walk_fixture::Prepared;
using guarded_walk_fixture::Section;
using guarded_walk_fixture::setDigimon;
using guarded_walk_fixture::setScript;
using guarded_walk_fixture::setTrigger;
using guarded_walk_fixture::setVariable;
using guarded_walk_fixture::spawnsOf;
using guarded_walk_fixture::unsetTrigger;
using guarded_walk_fixture::warpTo;
using guarded_walk_fixture::withMapHead;
using yaml_check::checkedYaml;

} // namespace

TEST_CASE("each NPC a map's MAPHEAD section spawns comes with the decision that leads to it") {
  constexpr std::uint16_t Map = 5;
  constexpr std::uint16_t Global = 0x40;
  constexpr std::uint16_t MapScript = 1;
  constexpr unsigned Recruited = 232;
  ScriptBuilder mapHead{{{Map, 16}, {dwe::formats::script::NewGameSection, 44}, {Global, 52}}};
  setScript(mapHead, MapScript, Map);                                  // 16
  ifTriggerElseGoto(mapHead, Recruited, true, 38);                     // 22: until recruited
  setDigimon(mapHead, 152, 1, false);                                  // 34
  setDigimon(mapHead, 77, 0, true);                                    // 38: always
  endSection(mapHead);                                                 // 42
  setScript(mapHead, MapScript, dwe::formats::script::NewGameSection); // 44
  endSection(mapHead);                                                 // 50
  setDigimon(mapHead, 9, 2, false);                                    // 52: loads no map's script
  endSection(mapHead);
  const auto scripts = withMapHead(mapHead, MapScript, enterOnlyScript());
  const auto spawns = spawnsOf(scripts);
  REQUIRE(spawns.size() == 2);
  CHECK(spawns[0].map == Map);
  CHECK(spawns[0].section == Map);
  CHECK(spawns[0].slot == 1);
  CHECK(spawns[0].species == 152);
  CHECK_FALSE(spawns[0].autotalk);
  REQUIRE(spawns[0].guard.terms.size() == 1);
  const BranchTerm& recruit = branchOf(spawns[0].guard.terms[0]);
  REQUIRE(recruit.tests.size() == 1);
  CHECK(recruit.tests[0].test == dwe::formats::script::ConditionTest::Trigger);
  CHECK(recruit.tests[0].code == 0x01); // a clear trigger
  REQUIRE_FALSE(recruit.tests[0].arguments.empty());
  CHECK(recruit.tests[0].arguments.back().value == static_cast<std::int32_t>(Recruited));
  CHECK(recruit.holds);
  CHECK(spawns[1].slot == 0);
  CHECK(spawns[1].autotalk);
  CHECK(spawns[1].guard.terms.empty());

  const dwe::formats::script::MapName mapName = onlyMapNamed(Map, "room01");
  const auto document =
      dwe::formats::script::mapHeadSpawnsToYaml(spawns, lookupOf(scripts), mapName);
  const std::string yaml = checkedYaml(document, "npc_spawns");
  CHECK(yaml.starts_with("spawns:\n- map: room01\n  slot: 1\n  species: 152\n  autotalk: false\n"
                         "  guard:\n    terms:\n    - if:\n      - test: trigger\n"));
  CHECK(yaml.contains("  source:\n    script: 0\n    section: 5\n    offset: 34\n"));
}

TEST_CASE(
    "a MAPHEAD spawn's paths are simplified, and the variables its section writes are named") {
  constexpr std::uint16_t Map = 5;
  constexpr std::uint16_t OtherMap = 6;
  constexpr std::uint16_t MapScript = 1;
  constexpr unsigned Chapter = 38;
  constexpr unsigned Rolled = 42;
  ScriptBuilder mapHead{{{Map, 12}, {OtherMap, 56}}};
  setScript(mapHead, MapScript, Map);          // 12
  ifVariableElseGoto(mapHead, Chapter, 3, 34); // 18
  setTrigger(mapHead, 9);                      // 30: the arms meet with different triggers
  ifVariableElseGoto(mapHead, Chapter, 3, 50); // 34: the same test again
  setDigimon(mapHead, 16, 4, false);           // 46: only in chapter 3
  setDigimon(mapHead, 77, 0, false);           // 50: on every path
  endSection(mapHead);                         // 54
  setScript(mapHead, MapScript, OtherMap);     // 56
  setVariable(mapHead, Rolled, 1);             // 62: the section writes what it tests
  ifVariableElseGoto(mapHead, Rolled, 1, 82);  // 66
  setDigimon(mapHead, 5, 6, false);            // 78
  endSection(mapHead);                         // 82
  const auto scripts = withMapHead(mapHead, MapScript, enterOnlyScript());
  const auto spawns = spawnsOf(scripts);
  REQUIRE(spawns.size() == 3);
  // Chapter 3 twice is one test, and "not chapter 3, then chapter 3" cannot run.
  CHECK(spawns[0].slot == 4);
  REQUIRE(spawns[0].guard.terms.size() == 1);
  CHECK(branchOf(spawns[0].guard.terms[0]).tests[0].test ==
        dwe::formats::script::ConditionTest::Pstat);
  CHECK(branchOf(spawns[0].guard.terms[0]).holds);
  CHECK(spawns[0].sectionWrites.empty());
  // Reached whatever the chapter: no decision left.
  CHECK(spawns[1].slot == 0);
  CHECK(spawns[1].guard.terms.empty());
  CHECK(spawns[2].slot == 6);
  REQUIRE(spawns[2].guard.terms.size() == 1);
  CHECK(spawns[2].sectionWrites == std::vector<std::uint16_t>{Rolled});

  const dwe::formats::script::MapName mapName = [](std::uint16_t) {
    return std::optional<std::string>{};
  };
  const auto document =
      dwe::formats::script::mapHeadSpawnsToYaml(spawns, lookupOf(scripts), mapName);
  const std::string yaml = checkedYaml(document, "npc_spawns");
  CHECK(yaml.contains("section_writes:"));
}

TEST_CASE("a new game's spawn on a step cell makes the opening's map change at once") {
  constexpr std::uint16_t MapScript = 1;
  constexpr std::uint16_t SpawnSection = 54;
  constexpr unsigned Room = 8;
  constexpr unsigned Opening = 7;
  constexpr unsigned OpeningExit = 9;
  constexpr unsigned Seen = 55;
  constexpr unsigned Started = 54;
  ScriptBuilder mapHead{{{dwe::formats::script::NewGameSection, CodeStart}}};
  setScript(mapHead, MapScript, dwe::formats::script::NewGameSection); // 8
  endSection(mapHead);                                                 // 14
  ScriptBuilder mapScript{{{SpawnSection, 12}, {dwe::formats::script::EnterSection, 44}}};
  ifTriggerElseGoto(mapScript, Seen, false, 30); // 12: once seen, the cell is the room's door
  warpTo(mapScript, Room, 1);                    // 24
  endSection(mapScript);                         // 28
  setTrigger(mapScript, Started);                // 30: before, it is the opening
  setTrigger(mapScript, Seen);                   // 34
  warpTo(mapScript, Opening, OpeningExit);       // 38
  endSection(mapScript);                         // 42
  endSection(mapScript);                         // 44: the entry section
  const auto scripts = withMapHead(mapHead, MapScript, mapScript);
  const auto newGame = dwe::formats::script::findNewGameTriggers(lookupOf(scripts));
  REQUIRE(newGame.has_value());
  const auto start = newGame.value_or(dwe::formats::script::NewGameTriggers{});
  const auto opening =
      dwe::formats::script::findNewGameOpening(start, SpawnSection, lookupOf(scripts));
  REQUIRE(opening.has_value());
  const auto found = opening.value_or(dwe::formats::script::NewGameOpening{});
  CHECK(found.exit == dwe::formats::script::NewGameExit);
  CHECK(found.section == SpawnSection);
  CHECK(found.screen == Opening);
  CHECK(found.screenExit == OpeningExit);
  CHECK(found.sets == std::vector<std::uint16_t>{Started, Seen});

  // A spawn on a cell that runs nothing, or on a confirm cell, makes no map change.
  constexpr std::uint8_t ConfirmCell = 80;
  CHECK_FALSE(dwe::formats::script::findNewGameOpening(start, 0, lookupOf(scripts)).has_value());
  CHECK_FALSE(
      dwe::formats::script::findNewGameOpening(start, ConfirmCell, lookupOf(scripts)).has_value());

  // The story says where it goes and what it sets.
  auto withOpening = start;
  withOpening.opening = found;
  const dwe::formats::script::MapName mapName =
      [](std::uint16_t map) -> std::optional<std::string> {
    return map == Opening ? std::optional<std::string>{"opening01"} : std::nullopt;
  };
  const auto storyDocument = dwe::formats::script::newGameTriggersToYaml(withOpening, mapName);
  const auto problems = dwe::formats::test::checkAgainstSchema(storyDocument, "new_game_story");
  CHECK_MESSAGE(problems.empty(), (problems.empty() ? std::string{} : problems.front()));
  const auto story = dwe::core::emitYaml(storyDocument);
  REQUIRE(story.has_value());
  CHECK(story->ends_with(
      "opening:\n  exit: 9\n  section: 54\n  to:\n    map: opening01\n    exit: 9\n  sets:\n  - 54\n"
      "  - 55\n"));
}

TEST_CASE("a new game's opening is left out when the walk cannot be sure of it") {
  using dwe::formats::script::findNewGameOpening;
  using dwe::formats::script::NewGameTriggers;
  constexpr std::uint16_t MapScript = 1;
  constexpr std::uint16_t SpawnSection = 54;
  constexpr unsigned Opening = 7;
  constexpr unsigned Elsewhere = 8;
  constexpr unsigned Started = 9;
  constexpr unsigned Partner = 0x203;
  // Section 54 goes to the opening; 55 goes elsewhere once the partner's trigger is set; 56 clears
  // a trigger the new game sets; 57 sets and clears one of its own.
  ScriptBuilder mapScript{{{SpawnSection, 20}, {55, 26}, {56, 46}, {57, 56}}};
  warpTo(mapScript, Opening, 1);                    // 20
  endSection(mapScript);                            // 24
  ifTriggerElseGoto(mapScript, Partner, false, 42); // 26
  warpTo(mapScript, Elsewhere, 1);                  // 38
  warpTo(mapScript, Opening, 1);                    // 42
  unsetTrigger(mapScript, Started);                 // 46
  warpTo(mapScript, Opening, 1);                    // 50
  endSection(mapScript);                            // 54
  setTrigger(mapScript, 3);                         // 56
  unsetTrigger(mapScript, 3);                       // 60
  warpTo(mapScript, Opening, 1);                    // 64
  endSection(mapScript);                            // 68
  const std::map<std::uint16_t, Prepared> scripts{{MapScript, prepare(mapScript)}};
  const NewGameTriggers start{.map = 0,
                              .script = MapScript,
                              .set = {Started},
                              .agreed = true,
                              .unknown = {Partner, 0x211},
                              .opening = {}};
  REQUIRE(findNewGameOpening(start, SpawnSection, lookupOf(scripts)).has_value());

  // The paths of the new game end with different triggers set.
  auto disagreed = start;
  disagreed.agreed = false;
  const auto notAgreed = findNewGameOpening(disagreed, SpawnSection, lookupOf(scripts));
  REQUIRE_FALSE(notAgreed.has_value());
  CHECK(notAgreed.error().message.contains("do not agree"));

  // Where it goes depends on a trigger the walk does not know: the partner's.
  const auto unknown = findNewGameOpening(start, 55, lookupOf(scripts));
  REQUIRE_FALSE(unknown.has_value());
  CHECK(unknown.error().message.contains("changes with the unknown triggers"));

  // Too many unknown triggers to try each way.
  auto many = start;
  many.unknown.clear();
  for (std::uint16_t trigger = 0x300;
       many.unknown.size() <= dwe::formats::script::MaximumOpeningUnknowns; ++trigger) {
    many.unknown.push_back(trigger);
  }
  const auto tooMany = findNewGameOpening(many, SpawnSection, lookupOf(scripts));
  REQUIRE_FALSE(tooMany.has_value());
  CHECK(tooMany.error().message.contains("more than the 8 tried each way"));

  // Its path clears a trigger the new game set, which the field would keep set.
  const auto clears = findNewGameOpening(start, 56, lookupOf(scripts));
  REQUIRE_FALSE(clears.has_value());
  CHECK(clears.error().message.contains("clears trigger 9"));

  // A trigger the new game leaves clear may be set and cleared again: it is not among the sets.
  const auto own = findNewGameOpening(start, 57, lookupOf(scripts));
  REQUIRE(own.has_value());
  CHECK(own.value_or(dwe::formats::script::NewGameOpening{}).sets.empty());
}

TEST_CASE(
    "a map change behind a recursion the walk cut reaches field/script_warps with the routine's site") {
  constexpr std::uint16_t House = 5;
  constexpr std::uint16_t Town = 7;
  constexpr std::uint16_t MapScript = 1;
  constexpr std::uint16_t StepSection = 51;
  constexpr unsigned Routine = CodeStart + 6;
  ScriptBuilder mapHead{{{House, CodeStart}}};
  setScript(mapHead, MapScript, House); // 8
  endSection(mapHead);                  // 14
  ScriptBuilder mapScript{{{StepSection, CodeStart}}};
  mapScript.u8({0x13, 0x00}).u16(Routine); // 8 jump_and_link
  endSection(mapScript);                   // 12
  mapScript.u8({0x13, 0x00}).u16(Routine); // 14: the routine: jump_and_link to itself
  warpTo(mapScript, Town, 2);              // 18
  mapScript.u8({0x15, 0x00});              // 22 jump_return
  const auto scripts = withMapHead(mapHead, MapScript, mapScript);
  const auto found = dwe::formats::script::findScriptWarps(lookupOf(scripts));
  const dwe::formats::script::MapName mapName =
      [](std::uint16_t map) -> std::optional<std::string> {
    if (map == House) {
      return std::string{dwe::test_support::RecursionWarpHouse};
    }
    return map == Town ? std::optional{std::string{dwe::test_support::RecursionWarpTown}}
                       : std::nullopt;
  };
  const auto document = dwe::formats::script::scriptWarpsToYaml(found, lookupOf(scripts), mapName);
  CHECK(dwe::formats::test::checkAgainstSchema(document, "script_warps").empty());
  const auto yaml = dwe::core::emitYaml(document);
  REQUIRE(yaml.has_value());
  CHECK(*yaml == dwe::test_support::RecursionWarpYaml);
}

TEST_CASE(
    "a call of the transport routine gives a map change per table entry, and an NPC's section is talk") {
  using dwe::formats::script::WarpVia;
  constexpr std::uint16_t House = 5;
  constexpr std::uint16_t MapScript = 1;
  constexpr std::uint16_t ConfirmSection = 81;
  constexpr std::uint16_t NpcSection = 3;
  constexpr std::uint16_t Town = 7;
  ScriptBuilder mapHead{{{House, CodeStart}}};
  setScript(mapHead, MapScript, House); // 8
  endSection(mapHead);                  // 14
  ScriptBuilder mapScript{{{ConfirmSection, 12}, {NpcSection, 16}}};
  callRoutine(mapScript, dwe::formats::script::TransportRoutine); // 12
  endSection(mapScript);                                          // 14
  warpTo(mapScript, Town, 2);                                     // 16
  endSection(mapScript);                                          // 20
  const auto scripts = withMapHead(mapHead, MapScript, mapScript);
  const dwe::formats::script::ScriptWarpSources sources{
      .talks = [](std::uint16_t map,
                  std::uint16_t section) { return map == House && section == NpcSection; },
      .transport = {{.map = 8, .exit = 9, .trigger = 300, .cost = 1000},
                    {.map = Town, .exit = 0, .trigger = 301, .cost = 1500}}};
  const auto found = dwe::formats::script::findScriptWarps(lookupOf(scripts), sources);
  // By section: the NPC's first, then the transport's picks in table order.
  REQUIRE(found.warps.size() == 3);
  CHECK(found.warps[0].via == WarpVia::Talk);
  CHECK(found.warps[0].section == NpcSection);
  CHECK_FALSE(found.warps[0].transport.has_value());
  for (std::size_t entry = 0; entry < 2; ++entry) {
    const auto& warp = found.warps[entry + 1];
    CHECK(warp.via == WarpVia::Confirm);
    CHECK(warp.section == ConfirmSection);
    REQUIRE(warp.transport.has_value());
    CHECK(warp.transport.value_or(dwe::formats::script::TransportPick{}).entry == entry);
    const auto& destination = sources.transport.at(entry);
    CHECK(warp.change.screen == destination.map);
    CHECK(warp.change.exit == destination.exit);
    const auto& terms = warp.change.path.guard.terms;
    REQUIRE(terms.size() == 3);
    const BranchTerm& trigger = branchOf(terms[0]);
    REQUIRE(trigger.tests.size() == 1);
    CHECK(trigger.tests[0].test == dwe::formats::script::ConditionTest::Trigger);
    CHECK(trigger.holds);
    const BranchTerm& money = branchOf(terms[1]);
    REQUIRE(money.tests.size() == 1);
    CHECK(money.tests[0].test == dwe::formats::script::ConditionTest::Money);
    REQUIRE(std::holds_alternative<ChoiceTerm>(terms[2].decision));
    CHECK(std::get<ChoiceTerm>(terms[2].decision) ==
          ChoiceTerm{.place = trigger.place, .arm = entry, .selection = true});
  }
  CHECK(found.warps[1].transport.value_or(dwe::formats::script::TransportPick{}).cost == 1000);
  CHECK(found.warps[2].transport.value_or(dwe::formats::script::TransportPick{}).cost == 1500);

  const dwe::formats::script::MapName mapName =
      [](std::uint16_t map) -> std::optional<std::string> {
    switch (map) {
    case House:
      return std::string{dwe::test_support::TransportWarpHouse};
    case Town:
      return std::string{dwe::test_support::TransportWarpTown};
    case 8:
      return std::string{dwe::test_support::TransportWarpFarm};
    default:
      return std::nullopt;
    }
  };
  const auto document = dwe::formats::script::scriptWarpsToYaml(found, lookupOf(scripts), mapName);
  const std::string yaml = checkedYaml(document, "script_warps");
  CHECK(yaml == dwe::test_support::TransportWarpYaml);
}
