#include <ScriptLuaReader.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "LuaReaderFixture.hpp"
#include "script/listing_vocabulary.hpp"

// The local functions of a story patch, with values for their parameters.
namespace script = dwe::formats::script;

namespace {

using lua_reader::errorOf;
using lua_reader::HandMapHead;
using lua_reader::lookupOf;
using lua_reader::read;
using lua_reader::StepModule7;
using lua_reader::warpsYaml;

constexpr std::string_view FunctionPatchName = "my_mod:story/patches/p.lua";

// A stand's sale, as vending_machine_009.lua: a function with four parameters that returns early,
// called with the prices and the texts of each option.
constexpr std::string_view SalePatch = R"lua(local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

local Apple <const> = 38
local Pear <const> = 44
local BagMax <const> = 99

local function sell(price, item, given, full)
  story.give_item(item, 1) -- item, amount
  if story.trigger(0) then
    story.set_dialog_owner(PLAYER)
    story.show_textbox(full)
    if story.items(item) >= BagMax then
      return
    end
    story.set_trigger(3)
  end
  story.reduce_money(price)
  story.show_textbox(given)
end

return {
  script = 1,
  rewrites = {
    [51] = function()
      local choice <const> = story.set_selection("stand.menu", 3)
      if choice == 0 then
        if story.money() >= 300 then
          sell(300, Apple, "stand.apple", "stand.full")
        end
      elseif choice == 1 then
        sell(600, Pear, "stand.pear", "stand.full")
      end
      return ENDED -- end_section
    end,
  },
}
)lua";

// A table's games, as card_duel_219.lua: functions that call functions, a text chosen by a
// parameter, the answer in a variable and a level added to a number. Level 1 of the training leads
// to room 8, the original to room 7.
constexpr std::string_view GamesPatch = R"lua(local story <const> = story
local ENDED <const> = story.ENDED
local PLAYER <const> = story.PLAYER

local ModeVariable <const> = 254
local Practice <const> = 0
local TrainingEasy <const> = 1
local Won <const> = 1

local function say(key)
  story.set_dialog_owner(PLAYER)
  story.show_textbox(key)
end

local function play(mode)
  story.set_var(ModeVariable, mode) -- var, value
  story.call_routine(265)
  local answer <const> = story.var(ModeVariable)
  if answer == 0 then
    say("table.closed")
  elseif answer == Won then
    say(mode == Practice and "table.practice_won" or "table.training_won")
  end
  if mode == 2 then
    story.warp_to(8, 1, 255)
  end
end

local function training()
  say("table.level")
  local level <const> = story.set_selection("table.levels", 3)
  if level >= 0 and level <= 2 then
    play(TrainingEasy + level)
  end
end

return {
  script = 1,
  sections = {
    [51] = function(original)
      say("table.welcome")
      local choice <const> = story.set_selection("table.menu", 3)
      if choice == 0 then
        return original()
      elseif choice == 1 then
        training()
      elseif choice == 2 then
        play(Practice)
      end
      return ENDED -- end_section
    end,
  },
}
)lua";

// A market's question, as card_market_128.lua: the option is tested by one if after another.
constexpr std::string_view MarketPatch = R"lua(local story <const> = story
return {
  script = 1,
  sections = {
    [51] = function()
      local choice <const> = story.set_selection("market.ask", 2)
      if choice == 2 then
        return story.ENDED
      end
      story.set_trigger(30)
      if choice ~= 0 then
        story.set_trigger(31)
        return story.ENDED
      end
      return story.warp_to(8, 1, 255)
    end,
  },
}
)lua";

script::ComposedLuaModule composedStand(std::string_view code) {
  auto patch = script::readLuaPatch(code, std::string{FunctionPatchName});
  REQUIRE_MESSAGE(patch.has_value(), errorOf(patch));
  const std::vector<script::LuaPatch> patches{*patch};
  auto result = script::composeLuaPatches(StepModule7, 1, patches);
  REQUIRE_MESSAGE(result.has_value(), errorOf(result));
  return *result;
}

script::LuaListing patchedListing(std::string_view code) {
  const script::ComposedLuaModule module = composedStand(code);
  auto listing = script::readLuaModule(module.code);
  REQUIRE_MESSAGE(listing.has_value(), module.located(errorOf(listing)));
  return *listing;
}

// The first operand of each instruction of an op, in the listing's order, without repeats.
std::vector<std::int32_t> firstOperands(const script::LuaListing& module, std::string_view op) {
  std::vector<std::int32_t> values;
  for (const script::ListingInstruction& instruction : module.listing.instructions) {
    if (instruction.op == op) {
      values.push_back(instruction.arguments.at(0).value);
    }
  }
  std::ranges::sort(values);
  const auto repeated = std::ranges::unique(values);
  values.erase(repeated.begin(), repeated.end());
  return values;
}

std::ptrdiff_t countOf(const script::LuaListing& module, std::string_view op, std::int32_t first) {
  return std::ranges::count_if(module.listing.instructions,
                               [&](const script::ListingInstruction& each) {
                                 return each.op == op && each.arguments.at(0).value == first;
                               });
}

using Triggers = std::array<bool, 5>;

constexpr std::int32_t WhenTrue = 21;
constexpr std::int32_t WhenFalse = 23;

// A section whose branch hangs from tests of triggers 1 to 4, {0} to {3} in the condition.
std::string groupedPatch(std::format_string<const std::string&, const std::string&,
                                            const std::string&, const std::string&>
                             condition) {
  const std::array tests{std::string{"story.trigger(1)"}, std::string{"story.trigger(2)"},
                         std::string{"story.trigger(3)"}, std::string{"story.trigger(4)"}};
  return std::format("return {{ script = 1, sections = {{ [51] = function()\n"
                     "  if {} then story.set_trigger({}) else story.set_trigger({}) end\n"
                     "  return story.ENDED\nend }} }}\n",
                     std::format(condition, tests[0], tests[1], tests[2], tests[3]), WhenTrue,
                     WhenFalse);
}

bool holds(const script::ListingInstruction& instruction, const Triggers& triggers) {
  bool result = false;
  for (const script::Condition& entry : instruction.conditions) {
    const bool cleared = (entry.code & script::vocabulary::ClearBit) != 0;
    const auto trigger = static_cast<std::size_t>(entry.arguments.at(0).value);
    const bool test = triggers.at(trigger) != cleared;
    result = entry.combine == script::Combine::And  ? result && test
             : entry.combine == script::Combine::Or ? result || test
                                                    : test;
  }
  return result;
}

// The trigger the section's ifs end up setting.
std::int32_t branchOf(const script::LuaListing& module, const Triggers& triggers) {
  const auto section =
      std::ranges::find(module.structured.routines, 51, &script::StructuredRoutine::section);
  REQUIRE(section != module.structured.routines.end());
  const script::StatementList* list = &section->body;
  while (const auto* branch = std::get_if<script::IfStatement>(&list->at(0).node)) {
    const auto& condition = module.listing.instructions.at(branch->condition.instruction);
    list = holds(condition, triggers) ? &branch->whenTrue : &branch->whenFalse;
  }
  const auto& run = std::get<script::RunStatement>(list->at(0).node);
  return module.listing.instructions.at(run.first).arguments.at(0).value;
}

bool shows(const script::LuaListing& module, std::string_view key) {
  return std::ranges::any_of(
      module.listing.instructions,
      [key](const script::ListingInstruction& each) { return each.text == key; });
}

// The error of reading a patch whose section 51 runs `body`, after `top`.
std::string bodyError(std::string_view top, std::string_view body) {
  const std::string code = std::string{top} +
                           "\nreturn { script = 1, sections = { [51] = function()\n" +
                           std::string{body} + "\nend } }\n";
  const auto patch = script::readLuaPatch(code, std::string{FunctionPatchName});
  if (!patch) {
    return errorOf(patch);
  }
  const std::vector<script::LuaPatch> patches{*patch};
  const auto module = script::composeLuaPatches(StepModule7, 1, patches);
  REQUIRE_MESSAGE(module.has_value(), errorOf(module));
  return module->located(errorOf(script::readLuaModule(module->code)));
}

} // namespace

TEST_CASE("a patch's local function runs with the values of each of its calls") {
  const script::LuaListing sale = patchedListing(SalePatch);
  CHECK(firstOperands(sale, "give_item") == std::vector<std::int32_t>{38, 44});
  CHECK(firstOperands(sale, "reduce_money") == std::vector<std::int32_t>{300, 600});
  CHECK(shows(sale, "stand.apple"));
  CHECK(shows(sale, "stand.pear"));
  CHECK(shows(sale, "stand.full"));
}

TEST_CASE("a patch's local functions take sums, texts chosen by a value and a choice's options") {
  const script::LuaListing games = patchedListing(GamesPatch);
  CHECK(firstOperands(games, "set_pstat") == std::vector<std::int32_t>{254});
  std::vector<std::int32_t> modes;
  for (const script::ListingInstruction& instruction : games.listing.instructions) {
    if (instruction.op == "set_pstat") {
      modes.push_back(instruction.arguments.at(1).value);
    }
  }
  std::ranges::sort(modes);
  CHECK(modes == std::vector<std::int32_t>{0, 1, 2, 3});
  CHECK(shows(games, "table.practice_won"));
  CHECK(shows(games, "table.training_won"));
}

TEST_CASE("the walk follows the warps of a patch's local function called with the right value") {
  std::map<std::uint16_t, script::LuaListing> modules;
  modules.emplace(script::MapHeadScript, read(HandMapHead));
  modules.emplace(1, patchedListing(GamesPatch));
  const std::string yaml = warpsYaml(lookupOf(modules));
  CHECK(yaml.contains("    map: room_7\n"));
  CHECK(yaml.contains("    map: room_8\n"));
}

TEST_CASE("a choice tested more than once reads as an arm for each option") {
  const script::LuaListing market = patchedListing(MarketPatch);
  // The cancel runs nothing after its return.
  CHECK(countOf(market, "set_trigger", 30) == 2);
  CHECK(countOf(market, "set_trigger", 31) == 1);
  CHECK(countOf(market, "warp_to", 8) == 1);
  std::map<std::uint16_t, script::LuaListing> modules;
  modules.emplace(script::MapHeadScript, read(HandMapHead));
  modules.emplace(1, market);
  CHECK(warpsYaml(lookupOf(modules)).contains("    map: room_8\n"));
}

TEST_CASE("a new local of a choice's name starts another choice") {
  const script::LuaListing module =
      patchedListing("return { script = 1, sections = { [51] = function()\n"
                     "  local choice <const> = story.set_selection(\"a\", 2)\n"
                     "  if choice == 0 then story.set_trigger(1) end\n"
                     "  local choice <const> = story.set_selection(\"b\", 2)\n"
                     "  if choice == 0 then story.set_trigger(2) end\n"
                     "  return story.ENDED\nend } }\n");
  CHECK(countOf(module, "set_trigger", 1) == 1);
  CHECK(countOf(module, "set_trigger", 2) == 1);
}

TEST_CASE("groups of tests run their branch for the same answers as Lua") {
  const std::array<std::string, 4> groups{
      groupedPatch("({0} and {1}) or ({2} and {3})"),
      groupedPatch("({0} or {1}) and ({2} or {3})"),
      groupedPatch("not ({0} or {1}) and ({2} or not ({3} and {0}))"),
      groupedPatch("not (({0} and {1}) or ({2} and {3}))"),
  };
  const std::array<bool (*)(const Triggers&), 4> expected{
      [](const auto& t) { return (t[1] && t[2]) || (t[3] && t[4]); },
      [](const auto& t) { return (t[1] || t[2]) && (t[3] || t[4]); },
      [](const auto& t) { return !(t[1] || t[2]) && (t[3] || !(t[4] && t[1])); },
      [](const auto& t) { return !((t[1] && t[2]) || (t[3] && t[4])); },
  };
  for (std::size_t index = 0; index < groups.size(); ++index) {
    CAPTURE(groups.at(index));
    const script::LuaListing module = patchedListing(groups.at(index));
    for (unsigned bits = 0; bits < 16; ++bits) {
      const Triggers triggers{false, (bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0,
                              (bits & 8) != 0};
      CAPTURE(bits);
      CHECK(branchOf(module, triggers) == (expected.at(index)(triggers) ? WhenTrue : WhenFalse));
    }
  }
}

TEST_CASE("a call the walk cannot work out is an error that names the patch and its line") {
  constexpr std::string_view Say = "local function say(key) story.show_textbox(key) end";
  CHECK(bodyError(Say, "say(\"a\", 2)")
            .starts_with("my_mod:story/patches/p.lua:3: routines.patch1_say takes 1 values, "
                         "not 2"));
  CHECK(bodyError("local function pay(price) story.reduce_money(price) end", "pay(story.var(5))")
            .starts_with("my_mod:story/patches/p.lua:3: value 1 of routines.patch1_pay is not "
                         "known before the script runs"));
  CHECK(bodyError("local function count(n) count(n + 1) end", "count(0)")
            .contains("called with too many different values"));
  CHECK(bodyError(Say, "tell(\"a\")").contains("not the story API nor a routine"));
  CHECK(bodyError("local function say(1) end", "say(1)").contains("where a name goes"));
  CHECK(bodyError("local function a() end\nlocal function a() end", "a()")
            .starts_with("my_mod:story/patches/p.lua:2: routines.a is defined twice"));
  // An error inside the function names its own line, not the call's.
  CHECK(bodyError("local function bad(n)\n  story.not_an_op(n)\nend", "bad(1)")
            .starts_with("my_mod:story/patches/p.lua:2: story.not_an_op"));
}

TEST_CASE("a parameter hides a named number") {
  const script::LuaListing module =
      patchedListing("local Price <const> = 5\n"
                     "local function pay(Price) story.reduce_money(Price) end\n"
                     "return { script = 1, sections = { [51] = function()\n"
                     "  pay(7)\n  pay(Price)\nend } }\n");
  CHECK(firstOperands(module, "reduce_money") == std::vector<std::int32_t>{5, 7});
}
