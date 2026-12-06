#include <CoreYaml.hpp>
#include <ScriptDisassembly.hpp>
#include <ScriptListing.hpp>
#include <ScriptLuaEmitter.hpp>
#include <ScriptLuaReader.hpp>
#include <ScriptStoryApiNames.hpp>
#include <ScriptStructuring.hpp>
#include <ScriptYaml.hpp>
#include <TestSkip.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "LuaParity.hpp"
#include "YamlListing.hpp"
#include "story_lua_harness.hpp"

using dwe::formats::script::convertScriptToLua;
using dwe::formats::script::LuaModule;
using dwe::formats::script::LuaModuleName;
using dwe::formats::script::ScriptListing;
using lua_parity::checkRaises;
using lua_parity::checkRunsLikeTheListing;
using lua_parity::convert;
using lua_parity::hasJumpStatement;
using lua_parity::testName;
using yaml_listing::YamlListing;

namespace {

template <typename T>
std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

} // namespace

TEST_CASE("a section id the table holds twice runs its first section as the game does") {
  YamlListing builder;
  builder.section(0x51, 0)
      .section(0x51, 16)
      .op(0, "play_sound", {{"bank", "1"}, {"sound", "2"}})
      .op(8, "end_section")
      .op(16, "play_sound", {{"bank", "3"}, {"sound", "4"}})
      .op(24, "end_section");
  const ScriptListing listing = builder.listing();
  const auto module = convert(listing);
  CHECK_MESSAGE(module.code.contains("    [0x0051] = routines.at_0000,\n"), module.code);
  CHECK_MESSAGE(module.code.contains(
                    "-- [0x0051] = routines.at_0010: the game runs the one at 0x0000 instead"),
                module.code);
  checkRunsLikeTheListing(listing, module, 1);
  const auto outcome =
      story_lua::runModule(module.code, 0x51, story_lua::randomWorld(1), story_lua::FullLimits);
  CHECK_MESSAGE(story_lua::describe(outcome).contains("play_sound(1,2)"),
                story_lua::describe(outcome));
}

TEST_CASE("an IF becomes its entries folded left to right with explicit parentheses") {
  YamlListing builder;
  builder.section(0x51, 0)
      .branch(0,
              {{.test = "trigger", .fields = {{"trigger", "3"}}},
               {.test = "pstat",
                .fields = {{"compare", "ge"}, {"combine", "and"}, {"pstat", "5"}, {"value", "2"}}},
               {.test = "money", .fields = {{"compare", "lt"}, {"combine", "or"}, {"value", "-1"}}},
               {.test = "goto_if_true", .fields = {{"target", "l_0010"}}}})
      .op(8, "end_section")
      .op(16, "play_sound", {{"bank", "1"}, {"sound", "2"}})
      .op(24, "end_section");
  const auto module = convert(builder.listing());
  CHECK_MESSAGE(
      module.code.find(
          "if (story.trigger(3) and story.var(5) >= 2) or story.money() < 4294967295 then") !=
          std::string::npos,
      module.code);
  CHECK(module.code.find("story.play_sound(1, 2) -- bank, sound") != std::string::npos);
  checkRunsLikeTheListing(builder.listing(), module, 16);
}

TEST_CASE("an IF entry with no AND or OR replaces the result so far, and the Lua says so") {
  // story/128 (0x0094): "trigger 8, trigger 9, and trigger 10" is "9 and 10" in the original
  // (script_interp.c: scriptIfInstruction sets the result to an entry with no connector).
  YamlListing builder;
  builder.section(0x51, 0)
      .branch(0, {{.test = "trigger", .fields = {{"trigger", "8"}}},
                  {.test = "trigger", .fields = {{"trigger", "9"}}},
                  {.test = "trigger", .fields = {{"combine", "and"}, {"trigger", "10"}}},
                  {.test = "goto_if_false", .fields = {{"target", "l_0010"}}}})
      .op(8, "play_sound", {{"bank", "1"}, {"sound", "2"}})
      .op(16, "end_section");
  const auto module = convert(builder.listing());
  CHECK_MESSAGE(module.code.find("if story.trigger(9) and story.trigger(10) then -- the original "
                                 "drops story.trigger(8): a test with no and/or replaces the "
                                 "result") != std::string::npos,
                module.code);
  checkRunsLikeTheListing(builder.listing(), module, 16);
}

TEST_CASE("a happiness test compares signed and a cleared trigger test is a not") {
  YamlListing builder;
  builder.section(0x51, 0)
      .branch(
          0,
          {{.test = "stat", .fields = {{"stat", "9"}, {"compare", "lt"}, {"value", "65534"}}},
           {.test = "trigger", .fields = {{"clear", "true"}, {"combine", "and"}, {"trigger", "7"}}},
           {.test = "goto_if_false", .fields = {{"target", "l_0010"}}}})
      .op(8, "end_section")
      .op(16, "end_script");
  const auto module = convert(builder.listing());
  CHECK_MESSAGE(module.code.find("story.stat(9) < -2 and not story.trigger(7)") !=
                    std::string::npos,
                module.code);
  checkRunsLikeTheListing(builder.listing(), module, 16);
}

TEST_CASE("a subroutine that ends the section ends the caller too") {
  YamlListing builder;
  builder.section(0x51, 0)
      .jump(0, "jump_and_link", 24)
      .op(8, "play_sound")
      .op(16, "end_section")
      .branch(24, {{.test = "pstat", .fields = {{"compare", "eq"}, {"pstat", "1"}, {"value", "0"}}},
                   {.test = "goto_if_true", .fields = {{"target", "l_0028"}}}})
      .op(32, "jump_return")
      .op(40, "end_section");
  const auto module = convert(builder.listing());
  CHECK(module.code.find("if routines.at_0018() == ENDED then return ENDED end") !=
        std::string::npos);
  checkRunsLikeTheListing(builder.listing(), module, 16);
}

TEST_CASE(
    "a wait loop is a while loop with a break and a selection is an if chain with the cancel last") {
  YamlListing builder;
  builder.section(0x51, 0)
      .branch(0, {{.test = "trigger", .fields = {{"trigger", "4"}}},
                  {.test = "goto_if_true", .fields = {{"target", "l_0010"}}}})
      .jump(8, "jump_to", 0)
      .choice(16, "set_selection", 0, {32, 40})
      .op(24, "end_section")
      .op(32, "warp_to", {{"screen", "12"}, {"exit", "2"}, {"section", "60"}})
      .op(40, "jump_to_file", {{"script", "63"}, {"section", "5"}});
  const auto module = convert(builder.listing());
  CHECK(module.code.find("while true do") != std::string::npos);
  CHECK(module.code.find("break") != std::string::npos);
  CHECK(
      module.code.find("local choice <const> = story.set_selection(\"story_900.text.0010\", 2)") !=
      std::string::npos);
  CHECK(module.code.find("return story.warp_to(12, 2, 60)") != std::string::npos);
  REQUIRE(module.texts.size() == 1);
  CHECK(module.texts[0].text == "Yes\nNo");
  checkRunsLikeTheListing(builder.listing(), module, 16);
}

TEST_CASE("a selection without its end marker asks before its cancel arm, and reads back so") {
  YamlListing builder;
  builder.section(0x51, 0)
      .choice(0, "set_selection", 0, {16, 24})
      .op(8, "play_sound", {{"bank", "1"}, {"sound", "2"}})
      .op(16, "set_trigger", {{"trigger", "203"}})
      .op(24, "end_section");
  ScriptListing listing = builder.listing();
  REQUIRE_FALSE(listing.instructions[0].cancelMarker);
  const auto guarded = convert(listing);
  const std::string guard = std::format("    else\n      {}\n", dwe::formats::script::CancelGuard);
  CHECK_MESSAGE(guarded.code.contains(guard), guarded.code);
  // With the improvement off the cancel runs on as in the original.
  checkRunsLikeTheListing(listing, guarded, 16);
  const auto read = dwe::formats::script::readLuaModule(guarded.code);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  const auto selection = std::ranges::find(read->listing.instructions, "set_selection",
                                           &dwe::formats::script::ListingInstruction::op);
  REQUIRE(selection != read->listing.instructions.end());
  CHECK_FALSE(selection->cancelMarker);

  // With its end marker (cancel_marker in the listing) the cancel arm is the original's own.
  listing.instructions[0].cancelMarker = true;
  const auto marked = convert(listing);
  CHECK_FALSE(marked.code.contains(dwe::formats::script::CancelGuard));
  const auto readMarked = dwe::formats::script::readLuaModule(marked.code);
  REQUIRE_MESSAGE(readMarked.has_value(), errorOf(readMarked));
  const auto markedSelection = std::ranges::find(readMarked->listing.instructions, "set_selection",
                                                 &dwe::formats::script::ListingInstruction::op);
  REQUIRE(markedSelection != readMarked->listing.instructions.end());
  CHECK(markedSelection->cancelMarker);
}

TEST_CASE("a species operand is written as its id and read back as its number") {
  YamlListing builder;
  builder.section(0x52, 0)
      .op(0, "load_digimon", {{"digimon", "1"}})
      .op(8, "unload_digimon", {{"model", "7"}})
      .op(16, "end_section");
  const ScriptListing listing = builder.listing();
  const std::vector<std::string> species{"species_a", "species_b"};
  LuaModuleName named = testName;
  named.species = species;
  const auto module = convertScriptToLua(listing, named);
  REQUIRE_MESSAGE(module.has_value(), errorOf(module));
  CHECK_MESSAGE(module->code.contains("story.load_species_model(\"species_b\")"), module->code);
  // A number with no id stays a number.
  CHECK_MESSAGE(module->code.contains("story.unload_species_model(7)"), module->code);
  const auto numbers = [&](std::span<const std::string> ids) {
    const auto read = dwe::formats::script::readLuaModule(module->code, nullptr, ids);
    REQUIRE_MESSAGE(read.has_value(), errorOf(read));
    std::vector<std::int32_t> values;
    for (const auto& instruction : read->listing.instructions) {
      if (!instruction.arguments.empty()) {
        values.push_back(instruction.arguments.front().value);
      }
    }
    return values;
  };
  CHECK(numbers(species) == std::vector<std::int32_t>{1, 7});
  // An id the reader has no number for reads as -1; the walks never read it.
  CHECK(numbers({}) == std::vector<std::int32_t>{-1, 7});
}

TEST_CASE("a switch past its last case runs the last arm") {
  YamlListing builder;
  builder.section(0x51, 0)
      .choice(0, "switch", 7, {8, 16, 24})
      .op(8, "end_section")
      .op(16, "show_textbox")
      .op(24, "entity_walk_to", {{"entity", "tamer"}, {"x", "-40"}, {"z", "120"}})
      .op(32, "end_script");
  const auto module = convert(builder.listing());
  CHECK(module.code.find("local value <const> = story.var(7)") != std::string::npos);
  CHECK(module.code.find("story.entity_walk_to(PLAYER, -40, 120, 0, 0)") != std::string::npos);
  checkRunsLikeTheListing(builder.listing(), module, 32);
}

TEST_CASE("two sections that share code and a loop with two ways in run as the listing runs") {
  YamlListing builder;
  builder.section(0x51, 0)
      .section(0x52, 24)
      .branch(0, {{.test = "trigger", .fields = {{"trigger", "1"}}},
                  {.test = "goto_if_true", .fields = {{"target", "l_0020"}}}})
      .op(8, "play_sound")
      .op(16, "delay")
      .op(24, "give_item")
      .op(32, "play_sound")
      .branch(40, {{.test = "trigger", .fields = {{"trigger", "2"}}},
                   {.test = "goto_if_true", .fields = {{"target", "l_0010"}}}})
      .op(48, "end_section");
  const ScriptListing listing = builder.listing();
  const auto structured = dwe::formats::script::structureScript(listing);
  REQUIRE(structured.has_value());
  const auto module = convert(listing);
  CHECK_FALSE(hasJumpStatement(module.code));
  checkRunsLikeTheListing(listing, module, 32);
}

TEST_CASE(
    "the module of a listing is the same bytes every time and its lines name their instructions") {
  YamlListing builder;
  builder.section(0x51, 0)
      .op(0, "show_textbox")
      .choice(8, "set_selection", 0, {24, 16})
      .op(16, "end_section")
      .op(24, "set_trigger", {{"trigger", "203"}})
      .op(32, "end_script");
  const ScriptListing listing = builder.listing();
  const auto first = convert(listing);
  const auto second = convert(listing);
  CHECK(first.code == second.code);
  const auto lines = dwe::core::emitYaml(dwe::formats::script::luaLinesToYaml(first));
  REQUIRE(lines.has_value());
  CHECK(*lines == dwe::core::emitYaml(dwe::formats::script::luaLinesToYaml(second)).value_or(""));
  std::vector<std::string_view> codeLines;
  for (std::size_t start = 0; start < first.code.size();) {
    const std::size_t end = first.code.find('\n', start);
    codeLines.emplace_back(first.code.data() + start, end - start);
    start = end + 1;
  }
  REQUIRE_FALSE(first.lines.empty());
  for (const auto& line : first.lines) {
    REQUIRE(line.line >= 1);
    REQUIRE(line.line <= codeLines.size());
    const std::size_t index = listing.indexAt(line.offset).value_or(listing.instructions.size());
    REQUIRE(index < listing.instructions.size());
    const std::string& op = listing.instructions[index].op;
    const bool flow = op == "if" || op == "switch";
    if (!flow && line.line > 1 && !codeLines[line.line - 1].contains("function")) {
      CHECK_MESSAGE(codeLines[line.line - 1].contains(op), codeLines[line.line - 1]);
    }
  }
  const auto texts = dwe::core::emitYaml(dwe::formats::script::luaTextsToYaml(first));
  REQUIRE(texts.has_value());
  CHECK(texts->find("text.0000: \"Hello\"") != std::string::npos);
  CHECK(texts->find("text.0008: \"Yes\\nNo\"") != std::string::npos);
}

TEST_CASE("an op the interpreter does not have raises an error where it would run") {
  checkRaises(YamlListing{}
                  .section(0xFE, 0x00)
                  .op(0x00, "play_sound", {{"bank", "1"}, {"sound", "2"}})
                  .op(0x04, "not_an_op")
                  .op(0x08, "end_section")
                  .listing(),
              "not_an_op is not an instruction the interpreter has");
}

TEST_CASE("a data block raises an error if the flow reaches it") {
  checkRaises(YamlListing{}
                  .section(0xFE, 0x00)
                  .op(0x00, "play_sound", {{"bank", "1"}, {"sound", "2"}})
                  .op(0x04, "data")
                  .listing(),
              "a data block is not code");
}

TEST_CASE("a switch with no cases raises an error") {
  checkRaises(YamlListing{}
                  .section(0xFE, 0x00)
                  .choice(0x00, "switch", 3, {})
                  .op(0x08, "end_section")
                  .listing(),
              "a switch with no cases");
}

TEST_CASE("every story API name and operand name is free of the forbidden words") {
  using dwe::formats::script::forbiddenWordIn;
  std::size_t ops = 0;
  for (unsigned code = 0; code <= 0xFF; ++code) {
    const auto opcode = static_cast<std::uint8_t>(code);
    const std::string_view op = dwe::formats::script::opcodeName(opcode);
    if (op.empty()) {
      continue;
    }
    ++ops;
    CAPTURE(op);
    CHECK_FALSE(forbiddenWordIn(dwe::formats::script::storyFunctionName(op)).has_value());
    for (const auto& operand : dwe::formats::script::opcodeOperands(opcode)) {
      CAPTURE(operand.name);
      CHECK_FALSE(
          forbiddenWordIn(dwe::formats::script::storyOperandName(operand.name)).has_value());
    }
  }
  CHECK(ops > 100);
  // Each rename names an op of the interpreter and gives it a name no other op has.
  for (const auto& rename : dwe::formats::script::storyFunctionRenames()) {
    CAPTURE(rename.listing);
    CHECK(dwe::formats::script::opcodeNamed(rename.listing).has_value());
    CHECK_FALSE(dwe::formats::script::opcodeNamed(rename.story).has_value());
  }
  CHECK(forbiddenWordIn("story.Load_DIGIMON(3)") == "digimon");
  CHECK(forbiddenWordIn("\xC9SONY\xFF") == "sony");
  CHECK_FALSE(forbiddenWordIn("a digit and a species").has_value());
}

TEST_CASE("no two ops share a story name and no op has two operands of one name") {
  std::set<std::string_view> functions;
  std::size_t ops = 0;
  for (unsigned code = 0; code <= 0xFF; ++code) {
    const std::string_view op = dwe::formats::script::opcodeName(static_cast<std::uint8_t>(code));
    if (!op.empty()) {
      ++ops;
      const auto name = dwe::formats::script::storyFunctionName(op);
      CAPTURE(name);
      CHECK(functions.insert(name).second);
      // An op's operands keep distinct names once renamed.
      std::set<std::string_view> operands;
      for (const auto& operand :
           dwe::formats::script::opcodeOperands(static_cast<std::uint8_t>(code))) {
        const auto operandName = dwe::formats::script::storyOperandName(operand.name);
        CAPTURE(operandName);
        CHECK(operands.insert(operandName).second);
      }
    }
  }
  CHECK(functions.size() == ops);
  std::set<std::string_view> renamed;
  for (const auto& rename : dwe::formats::script::storyFunctionRenames()) {
    CAPTURE(rename.story);
    CHECK(renamed.insert(rename.story).second);
  }
  std::set<std::string_view> renamedOperands;
  for (const auto& rename : dwe::formats::script::storyOperandRenames()) {
    CAPTURE(rename.story);
    CHECK(renamedOperands.insert(rename.story).second);
  }
}

TEST_CASE("a renamed op is called by its story name with its operands renamed") {
  const LuaModule module =
      convert(YamlListing{}
                  .section(0xFE, 0x00)
                  .op(0x00, "set_digimon", {{"digimon", "7"}, {"slot", "2"}, {"autotalk", "1"}})
                  .op(0x04, "end_section")
                  .listing());
  CHECK_MESSAGE(module.code.contains("story.spawn_npc(7, 2, 1) -- species, slot, autotalk"),
                module.code);
  CHECK_FALSE(dwe::formats::script::forbiddenWordIn(module.code).has_value());
}

TEST_CASE("a section that starts where no instruction decoded is an error and not a crash") {
  // One section (0xFE at 8) whose first opcode, 0x40, the interpreter does not have: the listing
  // has no instruction.
  const std::vector<std::byte> bytes = {std::byte{0x08}, std::byte{0x00}, std::byte{0xFE},
                                        std::byte{0x00}, std::byte{0x08}, std::byte{0x00},
                                        std::byte{0xFF}, std::byte{0xFF}, std::byte{0x40},
                                        std::byte{0x00}, std::byte{0xFF}, std::byte{0x00}};
  const auto disassembly = dwe::formats::script::disassembleScript(bytes);
  REQUIRE(disassembly.has_value());
  const ScriptListing listing = dwe::formats::script::listingOf(*disassembly);
  const auto module = convertScriptToLua(listing, testName);
  REQUIRE_FALSE(module.has_value());
  CHECK(module.error().message.contains("0x0008"));
}
