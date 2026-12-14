#include <ScriptDisassembly.hpp>
#include <ScriptListing.hpp>
#include <ScriptLuaEmitter.hpp>
#include <ScriptLuaReader.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "LuaParity.hpp"
#include "YamlListing.hpp"

using dwe::formats::script::ConditionTest;
using dwe::formats::script::convertScriptToLua;
using dwe::formats::script::LuaModuleName;
using dwe::formats::script::readLuaModule;
using dwe::formats::script::ScriptListing;
using yaml_listing::YamlListing;

namespace {

// Every op and IF test that names an item, items 128-131 past the original's.
ScriptListing itemListing() {
  YamlListing builder;
  builder.section(0x52, 0)
      .op(0, "give_item", {{"item", "131"}, {"amount", "1"}})
      .op(8, "remove_item", {{"item", "5"}, {"amount", "2"}})
      .op(16, "spawn_item", {{"item", "130"}, {"x", "10"}, {"z", "20"}})
      .op(24, "spawn_item_daily", {{"item", "131"}, {"x", "1"}, {"z", "2"}})
      .branch(32, {{.test = "item_count",
                    .fields = {{"item", "128"}, {"compare", "ge"}, {"value", "1"}}},
                   {.test = "wide_item_count",
                    .fields = {{"combine", "and"},
                               {"item", "131"},
                               {"compare", "lt"},
                               {"flags", "1"},
                               {"value", "10"}}},
                   {.test = "goto_if_false", .fields = {{"target", "l_0030"}}}})
      .op(40, "spawn_chest", {{"item", "129"}, {"x", "3"}, {"trigger", "40"}})
      .op(48, "end_section");
  return builder.listing();
}

std::vector<std::string> itemIds() {
  std::vector<std::string> ids(132);
  ids[128] = "my_mod:fang";
  ids[129] = "my_mod:shell";
  ids[130] = "my_mod:horn";
  ids[131] = "my_mod:claw";
  return ids;
}

using ItemUse = std::pair<std::string, std::int32_t>;

void addItems(std::string_view where, std::span<const dwe::formats::script::Argument> arguments,
              std::vector<ItemUse>& found) {
  for (const auto& argument : arguments) {
    if (argument.name == "item") {
      found.emplace_back(where, argument.value);
    }
  }
}

// What the item operands of a listing hold, in order: each op's item, then each IF test's.
std::vector<ItemUse> itemsOf(const ScriptListing& listing) {
  std::vector<ItemUse> found;
  for (const auto& instruction : listing.instructions) {
    addItems(instruction.op, instruction.arguments, found);
    for (const auto& condition : instruction.conditions) {
      const bool wide = condition.test == ConditionTest::WideItemCount;
      addItems(wide ? "wide_item_count" : "item_count", condition.arguments, found);
    }
  }
  return found;
}

// The module of a listing, with the items `items` names written as ids.
dwe::formats::script::LuaModule namedModule(const ScriptListing& listing,
                                            std::span<const std::string> items) {
  LuaModuleName name = lua_parity::testName;
  name.items = items;
  return lua_parity::compiled(convertScriptToLua(listing, name));
}

std::vector<ItemUse> readItems(std::string_view code, std::span<const std::string> items) {
  const auto read = readLuaModule(code, nullptr, {}, {}, items);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
  return itemsOf(read->listing);
}

} // namespace

TEST_CASE("an item operand the item list names is written as its id, the rest as numbers") {
  const std::vector<std::string> items = itemIds();
  const auto module = namedModule(itemListing(), items);
  for (const std::string_view line :
       {R"(story.give_item("my_mod:claw", 1))", "story.remove_item(5, 2)",
        R"(story.spawn_item("my_mod:horn", 10, 20))",
        R"(story.spawn_daily_item("my_mod:claw", 1, 2, 0, 0))",
        R"(story.items("my_mod:fang") >= 1)", R"(story.items_with_keeper("my_mod:claw") < 10)",
        R"(story.spawn_chest("my_mod:shell", 3, 0, 0, 0, 40))"}) {
    CHECK_MESSAGE(module.code.contains(line), line, "\n", module.code);
  }
}

TEST_CASE("without an item list every item stays a number") {
  const auto module = lua_parity::convert(itemListing());
  CHECK_MESSAGE(module.code.contains("story.give_item(131, 1)"), module.code);
  CHECK_MESSAGE(module.code.contains("story.items(128) >= 1"), module.code);
  CHECK_MESSAGE(module.code.contains("story.items_with_keeper(131) < 10"), module.code);
  CHECK_FALSE(module.code.contains("my_mod:"));
}

TEST_CASE("item ids read back to the numbers of the listing, given the item list") {
  const ScriptListing listing = itemListing();
  const std::vector<std::string> items = itemIds();
  const auto module = namedModule(listing, items);
  const auto original = itemsOf(listing);
  REQUIRE(original.size() == 7);
  CHECK(readItems(module.code, items) == original);
  CHECK(readItems(lua_parity::convert(listing).code, {}) == original);

  // An id the reader has no number for reads as -1; the walks never read it.
  const auto unnumbered = readItems(module.code, {});
  REQUIRE(unnumbered.size() == original.size());
  CHECK(unnumbered[0] == ItemUse{"give_item", -1});
  CHECK(unnumbered[1] == ItemUse{"remove_item", 5});
}

TEST_CASE("a count of an item id past the 8-bit items reads back as the wide test") {
  std::vector<std::string> items(301);
  items[300] = "my_mod:claw";
  constexpr std::string_view Module = R"lua(local story <const> = story
local ENDED <const> = story.ENDED
local routines = {}

function routines.reward()
  if story.items("my_mod:claw") >= 2 then
    story.give_item("my_mod:claw", 1)
  end
  return ENDED
end

return { script = 900, sections = { [5] = routines.reward } }
)lua";
  const auto read = readLuaModule(Module, nullptr, {}, {}, items);
  REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
  const auto found = itemsOf(read->listing);
  REQUIRE(found.size() == 2);
  CHECK(found[0] == ItemUse{"wide_item_count", 300});
  CHECK(found[1].second == 300);
}
