#include <CoreYaml.hpp>
#include <ScriptGuardedWalk.hpp>
#include <ScriptListing.hpp>
#include <ScriptLuaEmitter.hpp>
#include <ScriptLuaReader.hpp>
#include <ScriptStructuring.hpp>
#include <ScriptWarps.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "LuaReaderFixture.hpp"

namespace script = dwe::formats::script;

namespace {

using lua_reader::errorOf;
using lua_reader::lookupOf;
using lua_reader::prepare;
using lua_reader::Prepared;
using lua_reader::read;
using lua_reader::warpsYaml;

// MAPHEAD: map 5 and the new game's map load script 1.
constexpr std::string_view MapHead = R"(sections:
- id: 0x0005
  at: l_0008
- id: 0x00cc
  at: l_0010
instructions:
- at: 0x0008
  label: l_0008
  op: set_script
  script: 1
  map: 5
- at: 0x000e
  op: end_section
- at: 0x0010
  label: l_0010
  op: set_script
  script: 1
  map: 204
- at: 0x0016
  op: end_section
)";

// The map's script: chains of IF entries, a trigger set on the way, give_item, a subroutine, a
// SWITCH, a SET_SELECTION, the transport menu, a jump to another script and an NPC's section.
constexpr std::string_view MapScript = R"(sections:
- id: 0x0033
  at: l_0008
- id: 0x0051
  at: l_0048
- id: 0x0052
  at: l_0078
- id: 0x0053
  at: l_0090
- id: 0x0054
  at: l_0098
- id: 0x0003
  at: l_00a0
instructions:
- at: 0x0008
  label: l_0008
  op: if
  conditions:
  - test: trigger
    trigger: 10
  - test: trigger
    clear: true
    combine: and
    trigger: 11
  - test: goto_if_false
    target: l_0020
- at: 0x0010
  op: set_trigger
  trigger: 12
- at: 0x0018
  op: warp_to
  screen: 7
  exit: 2
  section: 255
- at: 0x0020
  label: l_0020
  op: if
  conditions:
  - test: pstat
    compare: ge
    pstat: 3
    value: 2
  - test: trigger
    combine: or
    trigger: 13
  - test: goto_if_false
    target: l_0030
- at: 0x0028
  op: warp_to
  screen: 8
  exit: 1
  section: 5
- at: 0x0030
  label: l_0030
  op: give_item
  item: 3
  amount: 1
- at: 0x0034
  op: if
  conditions:
  - test: trigger
    trigger: 0
  - test: goto_if_false
    target: l_0040
- at: 0x0038
  op: warp_to
  screen: 9
  exit: 0
  section: 255
- at: 0x0040
  label: l_0040
  op: jump_and_link
  target: l_0060
- at: 0x0044
  op: end_section
- at: 0x0048
  label: l_0048
  op: switch
  pstat: 4
  cases:
  - l_0050
  - l_0058
- at: 0x0050
  label: l_0050
  op: warp_to
  screen: 10
  exit: 1
  section: 255
- at: 0x0058
  label: l_0058
  op: end_section
- at: 0x0060
  label: l_0060
  op: if
  conditions:
  - test: trigger
    clear: true
    trigger: 14
  - test: goto_if_true
    target: l_0070
- at: 0x0068
  op: warp_to
  screen: 11
  exit: 3
  section: 255
- at: 0x0070
  label: l_0070
  op: jump_return
- at: 0x0078
  label: l_0078
  op: set_selection
  options:
  - l_0080
  - l_0088
  text: "Yes\nNo"
- at: 0x0080
  label: l_0080
  op: warp_to
  screen: 12
  exit: 0
  section: 255
- at: 0x0088
  label: l_0088
  op: end_section
- at: 0x0090
  label: l_0090
  op: jump_to_file
  script: 2
  section: 16
- at: 0x0098
  label: l_0098
  op: call_routine
  routine: 10
- at: 0x009c
  op: end_section
- at: 0x00a0
  label: l_00a0
  op: warp_to
  screen: 13
  exit: 4
  section: 255
)";

// Another script, whose section 16 the map's script jumps to.
constexpr std::string_view OtherScript = R"(sections:
- id: 0x0010
  at: l_0008
instructions:
- at: 0x0008
  label: l_0008
  op: warp_to
  screen: 14
  exit: 1
  section: 255
)";

std::map<std::uint16_t, Prepared> scripts() {
  std::map<std::uint16_t, Prepared> result;
  result.emplace(script::MapHeadScript, prepare(MapHead));
  result.emplace(1, prepare(MapScript));
  result.emplace(2, prepare(OtherScript));
  return result;
}

struct Emitted {
  std::string code;
  script::LuaLineMap lines;
};

Emitted emit(std::uint16_t id, const Prepared& prepared) {
  const script::LuaModuleName name{.script = id,
                                   .source = std::format("script/dg/{:03}", id),
                                   .textSource = std::format("story_{:03}", id)};
  const auto module = script::emitLuaModule(prepared.listing, prepared.structured, name);
  REQUIRE_MESSAGE(module.has_value(), errorOf(module));
  // Through the YAML of story/<n>_lines, as the command reads it.
  const auto lines = script::readLuaLineMap(script::luaLinesToYaml(*module));
  REQUIRE_MESSAGE(lines.has_value(), errorOf(lines));
  return {.code = module->code, .lines = *lines};
}

// Every script written to Lua and read back, with its line map or without.
std::map<std::uint16_t, script::LuaListing> readBack(const std::map<std::uint16_t, Prepared>& from,
                                                     bool withLines) {
  std::map<std::uint16_t, script::LuaListing> result;
  for (const auto& [id, prepared] : from) {
    const Emitted emitted = emit(id, prepared);
    auto module = script::readLuaModule(emitted.code, withLines ? &emitted.lines : nullptr);
    REQUIRE_MESSAGE(module.has_value(), errorOf(module), "\n", emitted.code);
    CHECK(module->script == id);
    CHECK(module->offsets == withLines);
    CHECK_FALSE(module->lineMapProblem.has_value());
    result.emplace(id, std::move(*module));
  }
  return result;
}

std::string withoutOffsets(std::string_view yaml) {
  std::string result;
  std::size_t at = 0;
  while (at < yaml.size()) {
    const std::size_t end = std::min(yaml.find('\n', at), yaml.size());
    const std::string_view line = yaml.substr(at, end - at);
    if (!line.contains("offset:")) {
      result += line;
      result += '\n';
    }
    at = end + 1;
  }
  return result;
}

} // namespace

TEST_CASE("a story module read back with its line map gives the listing's warps, offsets and all") {
  const auto original = scripts();
  const std::string expected = warpsYaml(lookupOf(original));
  // What the scripts have: the first section's three warps, its subroutine's and the others'.
  CHECK(expected.contains("    map: room_7\n"));
  CHECK(expected.contains("    map: room_14\n"));
  CHECK(expected.contains("  transport:\n"));
  CHECK(expected.contains("  via: talk\n"));
  CHECK(expected.contains("- forget:\n"));
  CHECK(expected.contains("- selection: 0\n"));
  CHECK(expected.contains("- switch: 0\n"));
  const auto modules = readBack(original, true);
  CHECK(warpsYaml(lookupOf(modules)) == expected);
  // The listing read back has the original's offsets for every instruction the Lua runs.
  const script::ScriptListing& listing = modules.at(1).listing;
  CHECK(listing.sections == original.at(1).listing.sections);
  for (const script::ListingInstruction& instruction : listing.instructions) {
    CHECK(original.at(1).listing.indexAt(instruction.offset).has_value());
  }
}

TEST_CASE("a story module read back without a line map gives the same warps without offsets") {
  const auto original = scripts();
  const auto modules = readBack(original, false);
  const std::string lifted = warpsYaml(lookupOf(modules));
  CHECK_FALSE(lifted.contains("offset:"));
  CHECK(lifted == withoutOffsets(warpsYaml(lookupOf(original))));
}

TEST_CASE("a line map that a later edit left behind is not used, and says why") {
  const Emitted emitted = emit(1, scripts().at(1));
  // One more line at the top moves every instruction one line down.
  const std::string edited = "-- a mod's note\n" + emitted.code;
  const script::LuaListing module = read(edited, &emitted.lines);
  CHECK_FALSE(module.offsets);
  REQUIRE(module.lineMapProblem.has_value());
  CHECK(module.lineMapProblem.value_or("").contains("line"));
}

TEST_CASE("a line map reads from its YAML and refuses what is not a line and an offset") {
  const auto good = dwe::core::parseYaml("10: 0x0040\n11: 72\n");
  REQUIRE(good.has_value());
  const auto lines = script::readLuaLineMap(*good);
  REQUIRE_MESSAGE(lines.has_value(), errorOf(lines));
  CHECK(*lines == script::LuaLineMap{{10, 0x40}, {11, 72}});
  const auto bad = dwe::core::parseYaml("x: 0x0040\n");
  REQUIRE(bad.has_value());
  CHECK_FALSE(script::readLuaLineMap(*bad).has_value());
}
