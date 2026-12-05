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

using dwe::formats::script::ChoiceTerm;
using dwe::formats::script::findMapChanges;
using dwe::formats::script::ForgetTerm;
using dwe::formats::script::listingOf;
using dwe::formats::script::MapChange;
using dwe::formats::script::readScriptListing;
using dwe::formats::script::scriptToYaml;
using dwe::formats::script::TriggerEffect;
using dwe::formats::script::WalkOptions;
using script_fixtures::ScriptBuilder;

namespace {

using guarded_walk_fixture::branchOf;
using guarded_walk_fixture::callRoutine;
using guarded_walk_fixture::changesAfterRoutine;
using guarded_walk_fixture::changesOfAlone;
using guarded_walk_fixture::changeTo;
using guarded_walk_fixture::changeWithTerms;
using guarded_walk_fixture::CodeStart;
using guarded_walk_fixture::endSection;
using guarded_walk_fixture::forgetOf;
using guarded_walk_fixture::giveItem;
using guarded_walk_fixture::ifTriggerElseGoto;
using guarded_walk_fixture::lookupOf;
using guarded_walk_fixture::prepare;
using guarded_walk_fixture::Prepared;
using guarded_walk_fixture::Section;
using guarded_walk_fixture::setTrigger;
using guarded_walk_fixture::warpTo;

} // namespace

TEST_CASE("a script listing read back from its YAML is the listing of its disassembly") {
  ScriptBuilder script{{{Section, CodeStart}}};
  ifTriggerElseGoto(script, 5, true, CodeStart + 16);
  warpTo(script, 3, 1);
  warpTo(script, 4, 2);
  endSection(script);
  const auto disassembly = dwe::formats::script::disassembleScript(script.bytes());
  REQUIRE(disassembly.has_value());
  const auto read = readScriptListing(scriptToYaml(*disassembly));
  REQUIRE(read.has_value());
  CHECK(*read == listingOf(*disassembly));
  CHECK(read->instructions[1].role == dwe::formats::script::FlowRole::MapChange);
  CHECK(read->instructions[1].argument("screen") == 3);
  CHECK(read->instructions[0].conditions.size() == 2);
}

TEST_CASE("each map change of a section comes with the decision that leads to it") {
  ScriptBuilder script{{{Section, CodeStart}}};
  ifTriggerElseGoto(script, 5, true, CodeStart + 16); // 8..19: if trigger 5 is clear, else go to 24
  warpTo(script, 3, 1);                               // 20
  warpTo(script, 4, 2);                               // 24
  const auto changes = changesOfAlone(script);
  REQUIRE(changes.size() == 2);
  const MapChange& whenClear = changeTo(changes, 3);
  CHECK(whenClear.exit == 1);
  CHECK(whenClear.arrivalSection == dwe::formats::script::NoArrivalSection);
  REQUIRE(whenClear.path.guard.terms.size() == 1);
  CHECK(branchOf(whenClear.path.guard.terms[0]).holds);
  REQUIRE(branchOf(whenClear.path.guard.terms[0]).tests.size() == 1);
  CHECK(branchOf(whenClear.path.guard.terms[0]).tests[0].code == 0x01);
  const MapChange& whenSet = changeTo(changes, 4);
  REQUIRE(whenSet.path.guard.terms.size() == 1);
  CHECK_FALSE(branchOf(whenSet.path.guard.terms[0]).holds);
  CHECK_FALSE(whenSet.path.guard.unstructured);
}

TEST_CASE("a trigger set on the path decides a later test of it, and the path keeps the effect") {
  ScriptBuilder script{{{Section, CodeStart}}};
  setTrigger(script, 5);                              // 8
  ifTriggerElseGoto(script, 5, true, CodeStart + 20); // 12..23
  warpTo(script, 3, 1);                               // 24
  warpTo(script, 4, 2);                               // 28
  const auto changes = changesOfAlone(script);
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].screen == 4);
  CHECK(changes[0].path.guard.terms.empty());
  CHECK(changes[0].path.effects == std::vector<TriggerEffect>{{.trigger = 5, .set = true}});
}

TEST_CASE("a new game's clear triggers decide the tests of them") {
  ScriptBuilder script{{{Section, CodeStart}}};
  ifTriggerElseGoto(script, 9, false, CodeStart + 16); // if trigger 9 is set
  warpTo(script, 3, 1);
  warpTo(script, 4, 2);
  const std::map<std::uint16_t, Prepared> scripts{{1, prepare(script)}};
  const auto changes = findMapChanges(1, Section, lookupOf(scripts),
                                      WalkOptions{.knownTriggers = {}, .othersClear = true});
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].screen == 4);
}

TEST_CASE(
    "the routines of the game that write triggers are each listed once, by a routine the game has") {
  using dwe::formats::script::WriteSet;
  std::set<std::pair<std::string_view, std::uint8_t>> seen;
  for (const auto& entry : dwe::formats::script::routineWrites()) {
    INFO(entry.op, " ", static_cast<unsigned>(entry.routine));
    CHECK(seen.emplace(entry.op, entry.routine).second);
    const bool callRoutine = entry.op == dwe::formats::script::CallRoutineOp;
    CHECK((callRoutine || entry.op == dwe::formats::script::CallDigimonRoutineOp));
    CHECK(entry.routine <= (callRoutine ? dwe::formats::script::LastCallRoutine
                                        : dwe::formats::script::LastDigimonRoutine));
    CHECK_FALSE(entry.source.empty());
    CHECK(entry.triggers.empty() == (entry.set == WriteSet::Any));
    CHECK(std::ranges::is_sorted(entry.triggers));
    CHECK(std::ranges::adjacent_find(entry.triggers) == entry.triggers.end());
  }
  // The discard menu sets trigger 3 (script_common.c: openDiscardItem); removing an item writes
  // none.
  const auto* discard = dwe::formats::script::routineWrites(dwe::formats::script::CallRoutineOp, 0);
  REQUIRE(discard != nullptr);
  CHECK(discard->triggers == std::vector<std::uint16_t>{3});
  CHECK(dwe::formats::script::routineWrites(dwe::formats::script::CallRoutineOp, 0x0c) == nullptr);
}

TEST_CASE(
    "a routine of the game that writes a trigger the path knew leaves a forget term and both arms of its test") {
  constexpr unsigned Trigger = 3;
  // Routine 0 is the discard menu, which writes trigger 3.
  const auto changes = changesAfterRoutine(Trigger, 0);
  REQUIRE(changes.size() == 2);
  for (const std::int32_t screen : {3, 4}) {
    const MapChange& change = changeWithTerms(changes, screen, 2);
    const ForgetTerm& forget = forgetOf(change.path.guard.terms[0]);
    CHECK(forget.place.script == 1);
    CHECK(forget.place.instruction == 1);
    CHECK(forget.triggers == std::vector<std::uint16_t>{Trigger});
    CHECK(branchOf(change.path.guard.terms[1]).holds == (screen == 3));
  }
}

TEST_CASE("give_item makes the walk forget trigger 0, where it leaves its result") {
  ScriptBuilder script{{{Section, CodeStart}}};
  giveItem(script, 1); // 8
  ifTriggerElseGoto(script, 0, true,
                    CodeStart + 20); // 12..23: if trigger 0 is clear, else go to 28
  warpTo(script, 3, 1);              // 24
  warpTo(script, 4, 2);              // 28
  const std::map<std::uint16_t, Prepared> scripts{{1, prepare(script)}};
  // A new game knows trigger 0 clear; the item given leaves it unknown.
  const auto changes = findMapChanges(1, Section, lookupOf(scripts),
                                      WalkOptions{.knownTriggers = {}, .othersClear = true});
  REQUIRE(changes.size() == 2);
  REQUIRE_FALSE(changeTo(changes, 4).path.guard.terms.empty());
  CHECK(forgetOf(changeTo(changes, 4).path.guard.terms[0]).triggers ==
        std::vector<std::uint16_t>{0});
}

TEST_CASE("a routine that writes known triggers leaves the tests of the others decided") {
  constexpr unsigned Trigger = 5;
  // The discard menu writes trigger 3 only; removing an item and routine 0x21, whose triggers no
  // path knows, leave no term.
  for (const unsigned routine : {0x00U, 0x0cU, 0x21U}) {
    INFO(routine);
    const auto changes = changesAfterRoutine(Trigger, routine);
    REQUIRE(changes.size() == 1);
    CHECK(changes[0].screen == 3);
    CHECK(changes[0].path.guard.terms.size() == (routine == 0 ? 1U : 0U));
  }
}

TEST_CASE("a routine whose writes the game does not bound makes the walk forget every trigger") {
  constexpr unsigned SaveMachine = 0x30; // it may load a saved game
  ScriptBuilder script{{{Section, CodeStart}}};
  callRoutine(script, SaveMachine);                    // 8
  ifTriggerElseGoto(script, 9, false, CodeStart + 18); // 10..21
  warpTo(script, 3, 1);                                // 22
  warpTo(script, 4, 2);                                // 26
  const std::map<std::uint16_t, Prepared> scripts{{1, prepare(script)}};
  const auto changes = findMapChanges(1, Section, lookupOf(scripts),
                                      WalkOptions{.knownTriggers = {}, .othersClear = true});
  REQUIRE(changes.size() == 2);
  CHECK(forgetOf(changeTo(changes, 3).path.guard.terms[0]).triggers.empty());
}

TEST_CASE("a map change after a call of a routine that returns and a jump is found") {
  constexpr unsigned Routine = CodeStart + 10;
  constexpr unsigned After = Routine + 2;
  ScriptBuilder script{{{Section, CodeStart}}};
  script.u8({0x13, 0x00}).u16(Routine); // 8 jump_and_link
  script.u8({0x16, 0x00}).u16(After);   // 12 jump_to
  endSection(script);                   // 16
  script.u8({0x15, 0x00});              // 18: the routine: jump_return
  warpTo(script, 3, 1);                 // 20
  const auto changes = changesOfAlone(script);
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].screen == 3);
  CHECK(changes[0].path.guard.terms.empty());
}

TEST_CASE("a decision whose arms meet again with the same state leaves no term after it") {
  ScriptBuilder script{{{Section, CodeStart}}};
  ifTriggerElseGoto(script, 7, false, CodeStart + 16); // 8..19: if trigger 7, else go to 24
  script.u8({0x1E, 0x00, 5, 1});                       // 20 set_pstat 5 = 1
  warpTo(script, 3, 1);                                // 24
  const auto changes = changesOfAlone(script);
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].path.guard.terms.empty());
}

TEST_CASE("a SWITCH gives each arm's map change a choice term") {
  ScriptBuilder script{{{Section, CodeStart}}};
  script.u8({0x18, 7})
      .u16(2)
      .u16(CodeStart + 8)
      .u16(CodeStart + 12); // 8 switch on pstat 7, 2 cases
  warpTo(script, 3, 1);     // 16
  warpTo(script, 4, 2);     // 20
  const auto changes = changesOfAlone(script);
  REQUIRE(changes.size() == 2);
  for (const std::int32_t screen : {3, 4}) {
    const MapChange& change = changeWithTerms(changes, screen, 1);
    REQUIRE(std::holds_alternative<ChoiceTerm>(change.path.guard.terms[0].decision));
    CHECK(std::get<ChoiceTerm>(change.path.guard.terms[0].decision).arm == (screen == 3 ? 0U : 1U));
    CHECK_FALSE(std::get<ChoiceTerm>(change.path.guard.terms[0].decision).selection);
  }
}

TEST_CASE(
    "a map change in a subroutine or in another script is found through the call or the jump") {
  ScriptBuilder caller{{{Section, CodeStart}}};
  caller.u8({0x13, 0x00}).u16(CodeStart + 12); // 8 jump_and_link 20
  caller.u8({0x17, 0x00}).u16(2).u16(0x40);    // 12 jump_to_file script 2, section 0x40
  endSection(caller);                          // 18
  warpTo(caller, 3, 1);                        // 20: the subroutine
  ScriptBuilder callee{{{0x40, CodeStart}}};
  warpTo(callee, 5, 0);
  const std::map<std::uint16_t, Prepared> scripts{{1, prepare(caller)}, {2, prepare(callee)}};
  const auto changes = findMapChanges(1, Section, lookupOf(scripts));
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].screen == 3);
  CHECK(changes[0].path.place.script == 1);

  ScriptBuilder returning{{{Section, CodeStart}}};
  returning.u8({0x13, 0x00}).u16(CodeStart + 12); // 8 jump_and_link 20
  returning.u8({0x17, 0x00}).u16(2).u16(0x40);    // 12 jump_to_file script 2, section 0x40
  endSection(returning);                          // 18
  returning.u8({0x15, 0x00});                     // 20 jump_return
  const std::map<std::uint16_t, Prepared> jumping{{1, prepare(returning)}, {2, prepare(callee)}};
  const auto jumped = findMapChanges(1, Section, lookupOf(jumping));
  REQUIRE(jumped.size() == 1);
  CHECK(jumped[0].screen == 5);
  CHECK(jumped[0].path.place.script == 2);
}

TEST_CASE(
    "paths merged past the limit still reach every map change, and no change after the merge is certain") {
  // Seven IFs, each of whose holding arm sets a trigger of its own: 128 paths that differ in what
  // they know.
  constexpr unsigned Decisions = 7;
  constexpr unsigned FirstTested = 10;
  constexpr unsigned FirstSet = 20;
  constexpr unsigned Block = 16; // an IF (12 bytes) and a set_trigger (4)
  ScriptBuilder script{{{Section, CodeStart}}};
  for (unsigned decision = 0; decision < Decisions; ++decision) {
    const unsigned at = CodeStart + (decision * Block);
    ifTriggerElseGoto(script, FirstTested + decision, false, at + Block);
    setTrigger(script, FirstSet + decision);
  }
  constexpr unsigned Last = CodeStart + (Decisions * Block);
  ifTriggerElseGoto(script, FirstSet, false,
                    Last + 16); // the first decision's trigger: known on some paths only
  warpTo(script, 4, 0);
  warpTo(script, 5, 0);
  const std::map<std::uint16_t, Prepared> scripts{{1, prepare(script)}};
  dwe::formats::script::WalkMonitor monitor;
  const auto merged =
      findMapChanges(1, Section, lookupOf(scripts),
                     {.knownTriggers = {},
                      .othersClear = false,
                      .maximumPaths = dwe::formats::script::DefaultMaximumPaths,
                      .maximumRoutineWalks = dwe::formats::script::DefaultMaximumRoutineWalks,
                      .monitor = &monitor});
  const auto enumerated =
      findMapChanges(1, Section, lookupOf(scripts),
                     {.knownTriggers = {},
                      .othersClear = false,
                      .maximumPaths = std::numeric_limits<std::size_t>::max(),
                      .maximumRoutineWalks = dwe::formats::script::DefaultMaximumRoutineWalks,
                      .monitor = nullptr});
  CHECK(monitor.merges == 1);
  const auto screens = [](const std::vector<MapChange>& changes) {
    std::set<std::optional<std::int32_t>> found;
    for (const MapChange& change : changes) {
      found.insert(change.screen);
    }
    return found;
  };
  CHECK(screens(enumerated) == std::set<std::optional<std::int32_t>>{4, 5});
  CHECK(screens(merged) == screens(enumerated));
  CHECK(enumerated.size() > dwe::formats::script::DefaultMaximumPaths);
  for (const MapChange& change : merged) {
    CHECK(change.path.guard.unstructured);
    // No decision is shared by every path, so none is left, and the first trigger is not known
    // after the merge.
    CHECK(change.path.guard.terms.size() <= 1);
    CHECK(std::ranges::none_of(
        change.path.state, [](const TriggerEffect& known) { return known.trigger == FirstSet; }));
  }
}
