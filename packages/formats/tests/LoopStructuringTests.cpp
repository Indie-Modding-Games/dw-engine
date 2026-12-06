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

using dwe::formats::script::ChoiceStatement;
using dwe::formats::script::FallbackReason;
using dwe::formats::script::LoopStatement;
using dwe::formats::script::measureStructure;
using dwe::formats::script::ScriptListing;
using dwe::formats::script::StatementList;
using dwe::formats::script::StructuredScript;

namespace {

using structuring_fixture::checkParity;
using structuring_fixture::ListingBuilder;
using structuring_fixture::sharedTailListing;
using structuring_fixture::statementAt;
using structuring_fixture::structure;
using structuring_fixture::structureWhole;

// A loop at 0x00, then a delay at 0x0a whose branch at 0x0e goes back to `secondTarget`.
ScriptListing twoBranchesBack(std::uint32_t secondTarget) {
  return ListingBuilder{}
      .section(0xFE, 0x00)
      .op(0x00, "play_sound")
      .branch(0x02, {{true, 0x00}})
      .op(0x0a, "delay")
      .branch(0x0e, {{true, secondTarget}})
      .op(0x16, "end_section")
      .listing();
}

} // namespace

TEST_CASE("a loop with two ways in becomes a state machine that runs the same") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .branch(0x00, {{true, 0x0a}})
                                    .op(0x08, "play_sound")
                                    .op(0x0a, "set_trigger")
                                    .branch(0x0c, {{true, 0x08}})
                                    .op(0x14, "end_section")
                                    .listing();
  const StructuredScript script = structure(listing);
  CHECK(script.routines[0].fallback == FallbackReason::Irreducible);
  CHECK(std::holds_alternative<dwe::formats::script::StateMachineStatement>(
      script.routines[0].body.at(0).node));
  checkParity(listing, script);
}

TEST_CASE("two loops in a row structure without a state machine") {
  const ScriptListing listing = twoBranchesBack(0x0a);
  const StructuredScript script = structureWhole(listing);
  const StatementList& body = script.routines[0].body;
  statementAt<LoopStatement>(body, 0);
  statementAt<LoopStatement>(body, 1);
  checkParity(listing, script);
}

TEST_CASE("a loop with two latches is one loop") {
  const ScriptListing listing = twoBranchesBack(0x00);
  const StructuredScript script = structureWhole(listing);
  CHECK(measureStructure(script).loops == 1);
  checkParity(listing, script);
}

TEST_CASE("an exit from the middle of a loop breaks to the code after it") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .op(0x00, "play_sound")
                                    .branch(0x02, {{true, 0x14}})
                                    .op(0x0a, "delay")
                                    .jump(0x0e, "jump_to", 0x00)
                                    .op(0x14, "set_trigger")
                                    .op(0x18, "end_section")
                                    .listing();
  const StructuredScript script = structureWhole(listing);
  const auto statistics = measureStructure(script);
  CHECK(statistics.loops == 1);
  CHECK(statistics.breaks == 1);
  statementAt<LoopStatement>(script.routines[0].body, 0);
  CHECK(statementAt<dwe::formats::script::RunStatement>(script.routines[0].body, 1).first == 4);
  checkParity(listing, script);
}

TEST_CASE("a switch inside a switch arm nests, and both meet after the outer one") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .choice(0x00, "switch", {0x08, 0x18})
                                    .choice(0x08, "switch", {0x10, 0x14})
                                    .op(0x10, "play_sound")
                                    .jump(0x12, "jump_to", 0x18)
                                    .op(0x14, "delay")
                                    .op(0x18, "set_trigger")
                                    .op(0x1c, "end_section")
                                    .listing();
  const StructuredScript script = structureWhole(listing);
  const auto& outer = statementAt<ChoiceStatement>(script.routines[0].body, 0);
  REQUIRE(outer.arms.size() == 2);
  CHECK(statementAt<ChoiceStatement>(outer.arms[0], 0).arms.size() == 2);
  CHECK(outer.arms[1].empty());
  CHECK(statementAt<dwe::formats::script::RunStatement>(script.routines[0].body, 1).first == 5);
  checkParity(listing, script);
}

TEST_CASE("an inner loop that leaves to the head of the outer one breaks to it") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .op(0x00, "play_sound")
                                    .op(0x02, "delay")
                                    .branch(0x04, {{true, 0x00}})
                                    .branch(0x0c, {{true, 0x02}})
                                    .branch(0x14, {{true, 0x00}})
                                    .op(0x1c, "end_section")
                                    .listing();
  const StructuredScript script = structureWhole(listing);
  const auto& outer = statementAt<LoopStatement>(script.routines[0].body, 0);
  CHECK(std::holds_alternative<LoopStatement>(outer.body.at(1).node));
  checkParity(listing, script);
}

// The inner loop leaves to two places of the outer one that only meet again at the outer head: one
// of them is its follow, and the other would have to start the outer loop over from inside the
// inner one.
TEST_CASE("an inner loop that leaves to two places of the outer one becomes a state machine") {
  const ScriptListing listing = ListingBuilder{}
                                    .section(0xFE, 0x00)
                                    .op(0x00, "play_sound")
                                    .op(0x02, "delay")
                                    .branch(0x04, {{true, 0x20}})
                                    .branch(0x0c, {{true, 0x28}})
                                    .jump(0x14, "jump_to", 0x02)
                                    .op(0x1c, "end_section")
                                    .op(0x20, "play_sound")
                                    .jump(0x22, "jump_to", 0x00)
                                    .op(0x28, "set_trigger")
                                    .jump(0x2a, "jump_to", 0x00)
                                    .listing();
  const StructuredScript script = structure(listing);
  CAPTURE(structure_parity::Outline::of(script.routines[0].body));
  CHECK(script.routines[0].fallback == FallbackReason::NestedExit);
  checkParity(listing, script);
}

TEST_CASE("too many copies of shared code make a state machine") {
  const ScriptListing listing = sharedTailListing();
  const StructuredScript script =
      structure(listing, {.sharedTailMinimum = 7, .duplicationLimit = 1});
  CHECK(script.routines[0].fallback == FallbackReason::Duplication);
  checkParity(listing, script);
}

// Random listings: plain ops, jumps, IFs with one or two gotos, switches, selections and ends,
// jumping anywhere. Whatever the shape, every routine structures and runs like its graph.
TEST_CASE("every routine of a random listing structures and runs like its graph") {
  std::uint32_t state = 12345;
  const auto next = [&](std::uint32_t bound) {
    state = (state * 1664525U) + 1013904223U;
    return (state >> 8U) % bound;
  };
  for (int round = 0; round < 400; ++round) {
    CAPTURE(round);
    const std::uint32_t count = 4 + next(14);
    const auto offsetOf = [](std::uint32_t index) { return index * 8; };
    ListingBuilder builder;
    builder.section(0xFE, 0);
    if (count > 6) {
      builder.section(0x51, offsetOf(next(count)));
    }
    for (std::uint32_t index = 0; index + 1 < count; ++index) {
      switch (next(7)) {
      case 0:
        builder.jump(offsetOf(index), "jump_to", offsetOf(next(count)));
        break;
      case 1:
        builder.branch(offsetOf(index), {{next(2) == 0, offsetOf(next(count))}});
        break;
      case 2:
        builder.branch(offsetOf(index), {{next(2) == 0, offsetOf(next(count))},
                                         {next(2) == 0, offsetOf(next(count))}});
        break;
      case 3:
        builder.op(offsetOf(index), next(3) == 0 ? "end_section" : "delay");
        break;
      case 4:
        builder.choice(offsetOf(index), next(2) == 0 ? "switch" : "set_selection",
                       {offsetOf(next(count)), offsetOf(next(count))});
        break;
      default:
        builder.op(offsetOf(index), "play_sound");
        break;
      }
    }
    builder.op(offsetOf(count - 1), "end_script");
    const ScriptListing listing = builder.listing();
    const StructuredScript script = structure(listing);
    for (const auto& routine : script.routines) {
      CHECK_FALSE(routine.body.empty());
    }
    checkParity(listing, script);
  }
}
