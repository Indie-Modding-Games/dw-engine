#include <doctest/doctest.h>

#include <string_view>

#include "ScriptWarpTestSupport.hpp"

namespace {

using GuardTerms = decltype(WarpGuard::terms);

// The guard terms of the one warp a document reads, two of them.
GuardTerms twoTermsOf(std::string_view yaml) {
  const auto warps = parseScriptWarps(yaml);
  REQUIRE_MESSAGE(warps.has_value(), errorOf(warps));
  REQUIRE(warps->size() == 1);
  REQUIRE(warps->front().guard.terms.size() == 2);
  return warps->front().guard.terms;
}

} // namespace

TEST_CASE("field script warps read every warp with its guards") {
  const auto warps = parseScriptWarps(R"(warps:
- map: room08
  via: step
  section: 51
  to:
    map: twna01
    exit: 2
  arrival_section: 60
  guard:
    terms:
    - if:
      - test: trigger
        clear: true
        trigger: 203
      - test: pstat
        compare: le
        pstat: 110
        value: 24
        combine: and
      holds: true
    - selection: 1
  sets_flags:
  - trigger: 12
    set: true
  source:
    script: 178
    section: 51
    offset: 288
- map: yaka22
  via: other
  section: 7
  teleport:
    pstat: 31
  script_guard:
    unstructured: true
    terms: []
  source:
    script: 90
    section: 7
)");
  REQUIRE_MESSAGE(warps.has_value(), errorOf(warps));
  REQUIRE(warps->size() == 2);
  const auto& door = (*warps)[0];
  CHECK(door.map == "room08");
  CHECK(door.via == WarpVia::Step);
  CHECK(door.section == 51);
  CHECK(door.targetMap == "twna01");
  CHECK(door.targetExit == 2);
  CHECK(door.arrivalSection == 60);
  REQUIRE(door.guard.terms.size() == 2);
  const auto& branch = std::get<GuardBranch>(door.guard.terms[0]);
  CHECK(branch.tests[0] == trigger(203, true));
  CHECK(branch.tests[1].test == "pstat");
  CHECK(branch.tests[1].combine == TestCombine::And);
  CHECK(std::get<GuardChoice>(door.guard.terms[1]) == GuardChoice{.arm = 1, .selection = true});
  CHECK(door.setsFlags.size() == 1);
  CHECK(door.source == "script 178, section 51, offset 0x0120");
  CHECK_FALSE((*warps)[1].targetMap.has_value());
  CHECK_FALSE((*warps)[1].arrivalSection.has_value());
  CHECK((*warps)[1].scriptGuard.unstructured);

  CHECK_FALSE(
      parseScriptWarps(
          "warps:\n- map: a\n  via: walk\n  section: 51\n  source: {script: 1, section: 51}\n")
          .has_value());
  CHECK_FALSE(parseScriptWarps("warps: []\nscripted_warps: []\n").has_value());
}

TEST_CASE("field script warps read a recursion term as the routine called again") {
  const GuardTerms terms = twoTermsOf(R"(warps:
- map: room08
  via: step
  section: 51
  to:
    map: twna01
    exit: 2
  guard:
    terms:
    - recursion:
        script: 63
        offset: 288
    - recursion:
        script: 64
  source:
    script: 178
    section: 51
)");
  CHECK(std::get<GuardRecursion>(terms[0]).site == "script 63, offset 0x0120");
  CHECK(std::get<GuardRecursion>(terms[1]).site == "script 64");
  CHECK_FALSE(
      parseScriptWarps(
          "warps:\n- map: a\n  via: step\n  section: 51\n  guard:\n    terms:\n    - recursion: "
          "{offset: 1}\n  source: {script: 1, section: 51}\n")
          .has_value());
}

TEST_CASE(
    "field script warps read a forget term as the site of game code and the triggers it may write") {
  const GuardTerms terms = twoTermsOf(R"(warps:
- map: a
  via: step
  section: 51
  to:
    map: b
    exit: 0
  guard:
    terms:
    - forget:
        script: 206
        offset: 1694
        triggers:
        - 3
    - forget:
        script: 7
  source:
    script: 206
    section: 51
)");
  CHECK(std::get<GuardForget>(terms[0]) ==
        GuardForget{.site = "script 206, offset 0x069e", .triggers = std::vector<std::int32_t>{3}});
  CHECK(std::get<GuardForget>(terms[1]) == GuardForget{.site = "script 7", .triggers = {}});
  CHECK_FALSE(
      parseScriptWarps(
          "warps:\n- map: a\n  via: step\n  section: 51\n  guard:\n    terms:\n    - forget: "
          "{script: 1, trigger: 3}\n  source: {script: 1, section: 51}\n")
          .has_value());
}

TEST_CASE("field script warps read the operands of item count, money, stat and condition tests") {
  const auto warps = parseScriptWarps(R"(warps:
- map: a
  via: step
  section: 51
  to: {map: b, exit: 0}
  guard:
    terms:
    - if:
      - {test: item_count, item: 115, compare: ge, value: 1}
      - {test: money, compare: lt, value: 400, combine: and}
      - {test: stat, stat: 8, compare: eq, value: 3, combine: or}
      - {test: condition, mask: 64, negate: 1, combine: and}
      - {test: pstat, pstat: 3, compare: eq, value: 1, combine: and}
      holds: true
  source: {script: 1, section: 51}
)");
  REQUIRE_MESSAGE(warps.has_value(), errorOf(warps));
  const auto& tests = std::get<GuardBranch>(warps->front().guard.terms.front()).tests;
  REQUIRE(tests.size() == 5);
  CHECK(tests[0].operand == 115);
  CHECK(tests[0].compare == Comparison::AtLeast);
  CHECK(tests[0].value == 1);
  CHECK(tests[1].compare == Comparison::Less);
  CHECK(tests[1].value == 400);
  CHECK(tests[1].combine == TestCombine::And);
  CHECK(tests[2].operand == 8);
  CHECK(tests[2].combine == TestCombine::Or);
  CHECK(tests[3].operand == 64);
  CHECK(tests[3].negate);
  CHECK(tests[4].test == "pstat");

  const auto badCompare = parseScriptWarps(R"(warps:
- map: a
  via: step
  section: 51
  guard: {terms: [{if: [{test: money, compare: about, value: 1}], holds: true}]}
  source: {script: 1, section: 51}
)");
  CHECK_FALSE(badCompare.has_value());
}

TEST_CASE("the field reads a talk warp and the transport menu's picks with their records") {
  const auto warps = parseScriptWarps(dwe::test_support::TransportWarpYaml);
  REQUIRE_MESSAGE(warps.has_value(), (warps ? std::string{} : warps.error().message));
  REQUIRE(warps->size() == 3);
  const ScriptWarp& talk = warps->at(0);
  CHECK(talk.via == dwe::game::field::WarpVia::Talk);
  CHECK(talk.targetMap == std::optional<std::string>{dwe::test_support::TransportWarpTown});
  CHECK_FALSE(talk.transport.has_value());
  for (std::size_t entry = 0; entry < 2; ++entry) {
    const ScriptWarp& pick = warps->at(entry + 1);
    CHECK(pick.via == dwe::game::field::WarpVia::Confirm);
    REQUIRE(pick.transport.has_value());
    const auto record = pick.transport.value_or(dwe::game::field::TransportPick{});
    CHECK(record.entry == static_cast<std::int32_t>(entry));
    CHECK(record.handOff == 0x4E3);
    REQUIRE(pick.guard.terms.size() == 3);
    CHECK(std::holds_alternative<GuardChoice>(pick.guard.terms[2]));
  }
  CHECK(warps->at(1).transport.value_or(dwe::game::field::TransportPick{}).cost == 1000);
  CHECK(warps->at(2).transport.value_or(dwe::game::field::TransportPick{}).cost == 1500);
  CHECK(warps->at(1).targetMap == std::optional<std::string>{dwe::test_support::TransportWarpFarm});
}
