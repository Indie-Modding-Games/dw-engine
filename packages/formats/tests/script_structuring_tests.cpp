#include <CoreYaml.hpp>
#include <ScriptListing.hpp>
#include <ScriptStructuring.hpp>
#include <ScriptYaml.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <ostream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "StructuringFixture.hpp"
#include "script/ScriptControlFlow.hpp"
#include "script/StructureStatistics.hpp"
#include "structure_parity.hpp"

using dwe::core::YamlNode;
using dwe::formats::script::buildScriptFlow;
using dwe::formats::script::ChoiceStatement;
using dwe::formats::script::FlowRole;
using dwe::formats::script::IfStatement;
using dwe::formats::script::LoopStatement;
using dwe::formats::script::measureStructure;
using dwe::formats::script::readScriptListing;
using dwe::formats::script::RoutineKind;
using dwe::formats::script::ScriptListing;
using dwe::formats::script::ScriptReference;
using dwe::formats::script::StatementList;
using dwe::formats::script::StructuredScript;
using dwe::formats::script::structureScript;
using dwe::formats::script::TailCallStatement;
using dwe::formats::script::TerminatorKind;

namespace {

using structuring_fixture::blockAt;
using structuring_fixture::checkParity;
using structuring_fixture::errorOf;
using structuring_fixture::ListingBuilder;
using structuring_fixture::sharedTailListing;
using structuring_fixture::statementAt;
using structuring_fixture::structure;

} // namespace

TEST_CASE("a listing reads back as its control flow") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .branch(0x00, {{false, 0x0c}, {true, 0x10}})
                                    .jump(0x08, "jump_and_link", 0x12)
                                    .op(0x0c, "set_trigger")
                                    .fileJump(0x0e, "jump_to_file_and_link", 203, 51)
                                    .fileJump(0x10, "jump_to_file", 7, 0xFE)
                                    .op(0x12, "jump_return")
                                    .listing();
  REQUIRE(listing.sections.size() == 1);
  CHECK(listing.sections[0].entry == 0x00);
  REQUIRE(listing.instructions.size() == 6);
  CHECK(listing.instructions[0].role == FlowRole::If);
  REQUIRE(listing.instructions[0].conditionalJumps.size() == 2);
  CHECK(listing.instructions[0].conditionalJumps[0].entry == 1);
  CHECK_FALSE(listing.instructions[0].conditionalJumps[0].whenTrue);
  CHECK(listing.instructions[0].conditionalJumps[1].target == 0x10);
  CHECK(listing.instructions[1].role == FlowRole::Call);
  CHECK(listing.instructions[1].targets == std::vector<std::uint32_t>{0x12});
  CHECK(listing.instructions[2].role == FlowRole::Plain);
  CHECK(listing.instructions[3].reference == ScriptReference{.script = 203, .section = 51});
  CHECK(listing.instructions[4].role == FlowRole::FileJump);
  CHECK(listing.instructions[5].role == FlowRole::Return);
  CHECK(listing.indexAt(0x0e) == 3);
  CHECK_FALSE(listing.indexAt(0x0d).has_value());
}

TEST_CASE("a listing whose jumps miss its instructions does not read") {
  CHECK_FALSE(
      readScriptListing(ListingBuilder{}.section(0xFE, 0x00).jump(0x00, "jump_to", 0x04).yaml()));
  CHECK_FALSE(
      readScriptListing(ListingBuilder{}.section(0xFE, 0x02).op(0x00, "end_section").yaml()));
  CHECK_FALSE(readScriptListing(YamlNode::scalar("not a listing")));
}

TEST_CASE("an IF with two gotos is a chain of two branches") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .op(0x00, "set_trigger")
                                    .branch(0x02, {{false, 0x0c}, {true, 0x0e}})
                                    .op(0x0a, "end_section")
                                    .op(0x0c, "end_section")
                                    .op(0x0e, "end_script")
                                    .listing();
  const auto flow = buildScriptFlow(listing);
  REQUIRE_MESSAGE(flow.has_value(), errorOf(flow));
  const auto& blocks = flow->graph.blocks;
  const auto& first = blocks[blockAt(flow->graph, 0)];
  CHECK(first.count == 1);
  CHECK(first.terminator.kind == TerminatorKind::Branch);
  CHECK(first.terminator.entry == 1);
  CHECK_FALSE(first.terminator.jumpsWhenTrue);
  CHECK(first.successors[0] == flow->graph.blockAt(3));
  const auto& chained = blocks[first.successors[1]];
  CHECK(chained.count == 0);
  CHECK(chained.terminator.entry == 2);
  CHECK(chained.successors == std::vector{blockAt(flow->graph, 4), blockAt(flow->graph, 2)});
  CHECK(blocks[blockAt(flow->graph, 2)].terminator.kind == TerminatorKind::Exit);
}

TEST_CASE("a switch goes to its cases and a selection also to the cancel after it") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .choice(0x00, "switch", {0x08, 0x0a})
                                    .choice(0x04, "set_selection", {0x08, 0x0a})
                                    .op(0x06, "end_section")
                                    .op(0x08, "end_section")
                                    .op(0x0a, "end_script")
                                    .section(0x51, 0x04)
                                    .listing();
  const auto flow = buildScriptFlow(listing);
  REQUIRE(flow.has_value());
  CHECK(flow->graph.blocks[blockAt(flow->graph, 0)].successors.size() == 2);
  CHECK(flow->graph.blocks[blockAt(flow->graph, 1)].successors.size() == 3);
}

TEST_CASE("flow that runs past the last instruction does not build") {
  const ScriptListing listing =
      ListingBuilder{}.section(0xFE, 0x00).op(0x00, "set_trigger").listing();
  CHECK_FALSE(buildScriptFlow(listing).has_value());
}

TEST_CASE("a section or a target with no instruction is an error of the flow and not a crash") {
  // listingOf does not check destinations as readScriptListing does: a script whose code stops
  // decoding keeps the sections that point at what did not decode.
  ScriptListing section = ListingBuilder{}.section(0xFE, 0x00).op(0x00, "end_section").listing();
  section.sections[0].entry = 0x02;
  const auto sectionFlow = buildScriptFlow(section);
  REQUIRE_FALSE(sectionFlow.has_value());
  CHECK(sectionFlow.error().message.contains("section 0x0002"));
  CHECK_FALSE(structureScript(section).has_value());

  ScriptListing target = ListingBuilder{}
                             .section(0xFE, 0x00)
                             .jump(0x00, "jump_to", 0x04)
                             .op(0x04, "end_section")
                             .listing();
  target.instructions[0].targets = {0x02};
  const auto targetFlow = buildScriptFlow(target);
  REQUIRE_FALSE(targetFlow.has_value());
  CHECK(targetFlow.error().message.contains("target 0x0002"));
}

TEST_CASE("an if whose arms meet becomes if/else and the code after it") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .branch(0x00, {{false, 0x0c}})
                                    .op(0x08, "set_trigger")
                                    .jump(0x0a, "jump_to", 0x0e)
                                    .op(0x0c, "unset_trigger")
                                    .op(0x0e, "play_sound")
                                    .op(0x10, "end_section")
                                    .listing();
  const StructuredScript script = structure(listing);
  REQUIRE(script.routines.size() == 1);
  const StatementList& body = script.routines[0].body;
  REQUIRE(body.size() == 2);
  const auto& branch = statementAt<IfStatement>(body, 0);
  CHECK(branch.whenTrue.size() == 1);
  CHECK(branch.whenFalse.size() == 1);
  CHECK(std::get<dwe::formats::script::RunStatement>(body[1].node).count == 2);
  CHECK_FALSE(script.routines[0].fallback.has_value());
  checkParity(listing, script);
}

TEST_CASE("a wait loop becomes a loop that breaks to the code after it") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .op(0x00, "delay")
                                    .branch(0x02, {{false, 0x00}})
                                    .op(0x0a, "end_section")
                                    .listing();
  const StructuredScript script = structure(listing);
  const StatementList& body = script.routines[0].body;
  const auto& loop = statementAt<LoopStatement>(body, 0);
  REQUIRE(loop.body.size() == 2);
  const auto& exit = statementAt<IfStatement>(loop.body, 1);
  CHECK(std::holds_alternative<dwe::formats::script::BreakStatement>(exit.whenTrue.at(0).node));
  CHECK(exit.whenFalse.empty());
  checkParity(listing, script);
}

TEST_CASE("a loop with two exits breaks to where they meet") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .op(0x00, "delay")
                                    .branch(0x02, {{true, 0x0e}, {false, 0x00}})
                                    .op(0x0c, "play_sound")
                                    .op(0x0e, "end_section")
                                    .listing();
  const StructuredScript script = structure(listing);
  CHECK_FALSE(script.routines[0].fallback.has_value());
  CHECK(measureStructure(script).loops == 1);
  checkParity(listing, script);
}

TEST_CASE("code that two paths reach outside the join becomes one shared tail") {
  const ScriptListing listing = sharedTailListing();
  const StructuredScript script = structure(listing);
  const auto statistics = measureStructure(script);
  CHECK(statistics.sharedTails == 1);
  CHECK(statistics.tailCalls == 2);
  CHECK(statistics.stateMachines == 0);
  REQUIRE(script.routines.size() == 2);
  CHECK(script.routines[1].kind == RoutineKind::SharedTail);
  CHECK(script.routines[1].instruction == 3);
  checkParity(listing, script);
}

// The common code is a loop both sections enter: as a shared tail it is one loop with one way in.
TEST_CASE("code that several sections jump to becomes one shared tail they call") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .section(0x05, 0x08)
                                    .op(0x00, "play_sound")
                                    .jump(0x02, "jump_to", 0x14)
                                    .op(0x08, "set_trigger")
                                    .jump(0x0c, "jump_to", 0x14)
                                    .op(0x10, "end_section")
                                    .op(0x14, "delay")
                                    .op(0x18, "set_trigger")
                                    .branch(0x1c, {{true, 0x14}})
                                    .op(0x24, "end_section")
                                    .listing();
  const StructuredScript script = structure(listing);
  CAPTURE(structure_parity::Outline::of(script.routines.back().body));
  REQUIRE(script.routines.size() == 3);
  CHECK(script.routines[2].kind == RoutineKind::SharedTail);
  CHECK(script.routines[2].instruction == 5);
  for (std::size_t section = 0; section < 2; ++section) {
    CHECK(statementAt<TailCallStatement>(script.routines[section].body, 1).instruction == 5);
  }
  CHECK(std::holds_alternative<LoopStatement>(script.routines[2].body.at(0).node));
  const auto statistics = measureStructure(script);
  CHECK(statistics.emittedInstructions == statistics.distinctInstructions);
  checkParity(listing, script);
}

TEST_CASE("a short shared tail is copied instead") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .branch(0x00, {{true, 0x10}})
                                    .op(0x08, "play_sound")
                                    .branch(0x0a, {{true, 0x12}})
                                    .op(0x10, "end_section")
                                    .op(0x12, "end_script")
                                    .listing();
  const StructuredScript script = structure(listing);
  CHECK(measureStructure(script).sharedTails == 0);
  CHECK(measureStructure(script).emittedInstructions == 4);
  checkParity(listing, script);
}

TEST_CASE("a jump into another section's code calls that section") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .section(0x51, 0x04)
                                    .op(0x00, "play_sound")
                                    .jump(0x02, "jump_to", 0x04)
                                    .op(0x04, "set_trigger")
                                    .op(0x06, "end_section")
                                    .listing();
  const StructuredScript script = structure(listing);
  REQUIRE(script.routines.size() == 2);
  const auto& call = statementAt<TailCallStatement>(script.routines[0].body, 1);
  CHECK(call.instruction == 2);
  checkParity(listing, script);
}

TEST_CASE("a jump_and_link target is a subroutine of its own") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .jump(0x00, "jump_and_link", 0x06)
                                    .op(0x04, "end_section")
                                    .op(0x06, "play_sound")
                                    .op(0x08, "jump_return")
                                    .listing();
  const StructuredScript script = structure(listing);
  REQUIRE(script.routines.size() == 2);
  CHECK(script.routines[1].kind == RoutineKind::Subroutine);
  CHECK(script.routines[1].instruction == 2);
  checkParity(listing, script);
}

TEST_CASE("switch and selection arms follow their cases, the selection's last arm is the cancel") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .choice(0x00, "set_selection", {0x06, 0x0a})
                                    .jump(0x02, "jump_to", 0x0e)
                                    .op(0x06, "play_sound")
                                    .jump(0x08, "jump_to", 0x0e)
                                    .op(0x0a, "set_trigger")
                                    .jump(0x0c, "jump_to", 0x0e)
                                    .choice(0x0e, "switch", {0x12, 0x14})
                                    .op(0x12, "end_section")
                                    .op(0x14, "end_script")
                                    .listing();
  const StructuredScript script = structure(listing);
  const StatementList& body = script.routines[0].body;
  CHECK(statementAt<ChoiceStatement>(body, 0).arms.size() == 3);
  CHECK(statementAt<ChoiceStatement>(body, 1).arms.size() == 2);
  checkParity(listing, script);
}
