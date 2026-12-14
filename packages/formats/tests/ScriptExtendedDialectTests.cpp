#include <ScriptDisassembly.hpp>
#include <ScriptListing.hpp>
#include <ScriptLuaEmitter.hpp>
#include <ScriptLuaReader.hpp>
#include <TextGameText.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "LuaParity.hpp"
#include "script_builder.hpp"

using dwe::formats::script::ConditionTest;
using dwe::formats::script::disassembleScript;
using dwe::formats::script::ScriptDialect;
using script_fixtures::ScriptBuilder;

namespace {

constexpr auto Extended = ScriptDialect::Extended;

ScriptBuilder wideScript() {
  ScriptBuilder script{{{0xFE, 8}}};
  script.u8({0x8C, 0x05}).u16(10000);                           // set_wreg 5, 10000
  script.u8({0x80, 0x00}).u16(300);                             // load_digimon_wide 300
  script.u8({0x81, 0x00}).u16(300).u8({0x02, 0x01});            // set_digimon_wide 300, 2, 1
  script.u8({0x19, 0x00, 0x27, 0x00, 0x05, 0x00}).u16(7);       // 22: IF wreg 5 == 7
  script.u8({0x18, 0x00}).u16(42).u8({0x19, 0x00});             // else jump to 42
  script.u8({0x83, 0x00}).u16(320).u8({0x01, 0x00});            // warp_to_wide 320, 1, 0
  script.u8({0x9F, 0x00}).u16(4).u16(30).u16(40).u16(9).u16(0); // spawn_item_daily
  script.u8({0xFE, 0x00, 0x00, 0x00, 0x00, 0x00});              // end_section, zero fill
  return script;
}

// IF items(300) >= 3 and items_with_keeper(300) < 10, else jump to the end of the section.
ScriptBuilder itemCountScript() {
  ScriptBuilder script{{{0xFE, 8}}};
  script.u8({0x19, 0x00});                                   // 8: IF
  script.u8({0x26, 0x00}).u16(300).u8({0x02, 0x00}).u16(3);  // items(300) >= 3
  script.u8({0xA6, 0x00}).u16(300).u8({0x05, 0x01}).u16(10); // and with the keeper's < 10
  script.u8({0x18, 0x00}).u16(36).u8({0x19, 0x00});          // else jump to 36
  script.u8({0x8C, 0x01}).u16(2);                            // set_wreg 1, 2
  script.u8({0xFE, 0x00, 0x00, 0x00});                       // 36: end_section, zero fill
  return script;
}

} // namespace

TEST_CASE("the extended dialect's ops are unknowns to the original's interpreter") {
  ScriptBuilder script{{{0xFE, 8}}};
  script.u8({0x8C, 0x05}).u16(10000);
  script.u8({0xFF, 0x00});
  const auto original = disassembleScript(script.bytes());
  REQUIRE(original.has_value());
  CHECK(original->unknowns.size() == 1);
  const auto extended = disassembleScript(script.bytes(), Extended);
  REQUIRE(extended.has_value());
  CHECK(extended->unknowns.empty());
  REQUIRE(extended->instructions.size() == 2);
  const auto& setWreg = extended->instructions.front();
  CHECK(dwe::formats::script::opcodeName(setWreg.opcode) == "set_wreg");
  REQUIRE(setWreg.arguments.size() == 2);
  CHECK(setWreg.arguments[0].value == 5);
  CHECK(setWreg.arguments[1].value == 10000);
}

TEST_CASE("an extended script decodes its wide ops and IF and ends in its zero fill") {
  const auto disassembly = disassembleScript(wideScript().bytes(), Extended);
  REQUIRE(disassembly.has_value());
  CHECK(disassembly->unknowns.empty());
  REQUIRE(disassembly->instructions.size() == 7);
  const auto& condition = disassembly->instructions[3].conditions.front();
  CHECK(condition.test == ConditionTest::WideRegister);
  CHECK(condition.arguments.back().value == 7);

  ScriptBuilder exact{{{0xFE, 8}}};
  exact.u8({0x8C, 0x01}).u16(2).u8({0xFE, 0x00});
  const auto ended = disassembleScript(exact.bytes(), Extended);
  REQUIRE(ended.has_value());
  CHECK(ended->unknowns.empty());
  CHECK(disassembleScript(exact.bytes())->unknowns.size() == 1);
}

TEST_CASE("an extended script lifts to the wide orders with species ids") {
  std::vector<std::string> species(301);
  species[300] = "my_mod:pebble";
  const auto disassembly = disassembleScript(wideScript().bytes(), Extended);
  REQUIRE(disassembly.has_value());
  const auto listing = dwe::formats::script::listingOf(*disassembly);
  auto name = lua_parity::testName;
  name.species = species;
  const auto module = lua_parity::compiled(dwe::formats::script::convertScriptToLua(listing, name));
  CHECK_MESSAGE(module.code.contains("story.set_wreg(5, 10000)"), module.code);
  CHECK_MESSAGE(module.code.contains("story.load_species_model_wide(\"my_mod:pebble\")"),
                module.code);
  CHECK_MESSAGE(module.code.contains("story.spawn_npc_wide(300, 2, 1)"), module.code);
  CHECK_MESSAGE(module.code.contains("story.wreg(5) == 7"), module.code);
  CHECK_MESSAGE(module.code.contains("story.warp_to_wide(320, 1, 0)"), module.code);
  CHECK_MESSAGE(module.code.contains("story.spawn_daily_item(4, 30, 40, 9, 0)"), module.code);
}

TEST_CASE("an extended text keeps a plain letter in one byte beside the font's cells") {
  std::vector<std::byte> bytes{std::byte{'H'}, std::byte{'i'}, std::byte{'.'}};
  const auto end = dwe::formats::text::encodeScriptText("");
  REQUIRE(end.has_value());
  bytes.insert(bytes.end(), end->begin(), end->end());
  const auto packed =
      dwe::formats::text::decodeScriptText(bytes, dwe::formats::text::ScriptTextForm::PackedAscii);
  REQUIRE(packed.has_value());
  CHECK(packed->text == "Hi.");
  CHECK_FALSE(dwe::formats::text::decodeScriptText(bytes).has_value());
}

TEST_CASE("an extended IF counts a wide item, with the item keeper's count when its flag is set") {
  const auto disassembly = disassembleScript(itemCountScript().bytes(), Extended);
  REQUIRE(disassembly.has_value());
  CHECK(disassembly->unknowns.empty());
  const auto& conditions = disassembly->instructions.front().conditions;
  REQUIRE(conditions.size() == 3);
  for (const auto& condition : {conditions[0], conditions[1]}) {
    CHECK(condition.test == ConditionTest::WideItemCount);
    REQUIRE(condition.arguments.size() == 4);
    CHECK(condition.arguments[0].value == 300);
  }
  CHECK(conditions[0].combine == dwe::formats::script::Combine::Replace);
  CHECK(conditions[0].arguments[2].value == 0);
  CHECK(conditions[1].combine == dwe::formats::script::Combine::And);
  CHECK(conditions[1].arguments[1].value == 5);
  CHECK(conditions[1].arguments[2].value == 1);
  CHECK(conditions[1].arguments[3].value == 10);

  const auto original = disassembleScript(itemCountScript().bytes());
  REQUIRE(original.has_value());
  REQUIRE_FALSE(original->unknowns.empty());
  CHECK(std::ranges::any_of(original->unknowns, [](const std::string& unknown) {
    return unknown.contains("IF test 0x26 is not one the interpreter has");
  }));
}

TEST_CASE("a wide item count lifts to story.items or story.items_with_keeper and reads back") {
  const auto disassembly = disassembleScript(itemCountScript().bytes(), Extended);
  REQUIRE(disassembly.has_value());
  const auto module = lua_parity::convert(dwe::formats::script::listingOf(*disassembly));
  CHECK_MESSAGE(module.code.contains("story.items(300) >= 3"), module.code);
  CHECK_MESSAGE(module.code.contains("story.items_with_keeper(300) < 10"), module.code);

  const auto read = dwe::formats::script::readLuaModule(module.code);
  REQUIRE_MESSAGE(read.has_value(), read.error().message);
  const auto& instructions = read->listing.instructions;
  const auto withIf = std::ranges::find_if(
      instructions, [](const auto& instruction) { return instruction.conditions.size() >= 2; });
  REQUIRE(withIf != instructions.end());
  const auto& tests = withIf->conditions;
  CHECK(std::ranges::all_of(tests.begin(), tests.begin() + 2, [](const auto& condition) {
    return condition.test == ConditionTest::WideItemCount;
  }));
  CHECK(tests[0].code == 0x26);
  CHECK(tests[1].code == 0xA6);
  CHECK(tests[1].arguments[2].value == 1);
}
