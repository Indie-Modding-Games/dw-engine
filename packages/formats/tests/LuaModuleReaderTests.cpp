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

using lua_reader::handWarps;
using lua_reader::read;
using lua_reader::readError;

// A step section with IF chains, a trigger set and a subroutine.
constexpr std::string_view StepModule = R"lua(local story <const> = story
local ENDED <const> = story.ENDED
local routines = {}

-- Stepping on cell 51.
function routines.step()
  if story.trigger(10) and not story.trigger(11) then
    story.set_trigger(12)
    return story.warp_to(7, 2, 255)
  elseif story.trigger(20) and (story.var(3) >= 2 or story.items(4) < 1) then
    return story.warp_to(8, 1, 5)
  end
  if routines.door() == ENDED then return ENDED end
  return ENDED
end

function routines.door()
  if not (story.money() >= 4294967295) then
    return story.warp_to(9, 0, 255)
  end
  return
end

return { script = 1, sections = { [51] = routines.step } }
)lua";

// The first IF's entries in a warp's guard.
constexpr std::string_view FirstTests = R"(    - if:
      - test: trigger
        trigger: 10
      - test: trigger
        clear: true
        combine: and
        trigger: 11
)";

// The elseif's entries: its own test last, the parentheses first.
constexpr std::string_view SecondTests = R"(    - if:
      - test: pstat
        compare: ge
        pstat: 3
        value: 2
      - test: item_count
        combine: or
        item: 4
        compare: lt
        value: 1
      - test: trigger
        combine: and
        trigger: 20
)";

// A warp of section 51 of the step module to a room by its guard's terms.
std::string stepWarp(std::string_view room, std::string_view rest) {
  return std::format("- map: room_a\n  via: step\n  section: 51\n  to:\n    map: {}\n{}", room,
                     rest);
}

// Its warps: the conditions read left to right, as the emitter writes them.
std::string stepWarps() {
  constexpr std::string_view Source = "  source:\n    script: 1\n    section: 51\n";
  const std::string holds = "      holds: true\n";
  const std::string fails = "      holds: false\n";
  return std::format(
      "warps:\n{}{}{}",
      stepWarp("room_7", std::format("    exit: 2\n  guard:\n    terms:\n{}{}"
                                     "  sets_flags:\n  - trigger: 12\n"
                                     "    set: true\n{}",
                                     FirstTests, holds, Source)),
      stepWarp("room_8", std::format("    exit: 1\n  arrival_section: 5\n"
                                     "  guard:\n    terms:\n{}{}{}{}{}",
                                     FirstTests, fails, SecondTests, holds, Source)),
      stepWarp("room_9", std::format("    exit: 0\n  guard:\n    terms:\n{}{}{}{}"
                                     "    - if:\n      - test: money\n"
                                     "        compare: ge\n        value: -1\n"
                                     "{}{}",
                                     FirstTests, fails, SecondTests, fails, fails, Source)));
}

} // namespace

TEST_CASE("a hand-written module gives its warps with their conditions, read left to right") {
  CHECK(handWarps(StepModule) == stepWarps());
}

TEST_CASE("an engine routine past the game's numbers writes no trigger the walk would forget") {
  // Routine 256 (an engine's own, as the shop job's) is not the game's routine 0, which may write
  // triggers: the test of trigger 5 after it stays decided.
  const std::string yaml = handWarps(R"lua(local story <const> = story
local routines = {}

function routines.step()
  story.set_trigger(5)
  story.call_routine(256)
  if story.trigger(5) then
    return story.warp_to(7, 2, 255)
  end
  return story.warp_to(8, 1, 255)
end

return { script = 1, sections = { [51] = routines.step } }
)lua");
  CHECK(yaml.contains("map: room_7"));
  CHECK_FALSE(yaml.contains("map: room_8"));
  CHECK_FALSE(yaml.contains("forget"));
}

TEST_CASE("a hand-written choice, loop and state machine read as the emitter writes them") {
  const std::string yaml = handWarps(R"lua(local story <const> = story
local ENDED <const> = story.ENDED
local routines = {}

function routines.talk()
  do
    local choice <const> = story.set_selection("story_001.text.0010", 2)
    if choice == 0 then
      return story.warp_to(7, 0, 255)
    elseif choice == 1 then
      story.delay(10)
    else
      return ENDED
    end
  end
  while true do
    if story.trigger(30) then
      break
    end
    story.delay(1)
  end
  do
    local state1 = 0
    while true do
      if state1 == 0 then
        state1 = 1
      elseif state1 == 1 then
        return story.warp_to(8, 0, 255)
      end
    end
  end
end

return { script = 1, sections = { [0x0003] = routines.talk } }
)lua");
  CHECK(yaml.contains("    - selection: 0\n"));
  CHECK(yaml.contains("    map: room_7\n"));
  // The warp after the loop and inside the machine is unstructured.
  CHECK(yaml.contains("    unstructured: true\n"));
  CHECK(yaml.contains("    map: room_8\n"));
}

TEST_CASE("Lua the reader cannot follow is an error that names its line") {
  constexpr std::string_view Head = "local routines = {}\nfunction routines.a()\n";
  constexpr std::string_view Tail =
      "\nend\nreturn { script = 1, sections = { [1] = routines.a } }\n";
  const auto errorFor = [&](std::string_view body) {
    return readError(std::string{Head} + std::string{body} + std::string{Tail});
  };
  const std::string group = "((story.trigger(1) and story.trigger(2)) or (story.trigger(3) and "
                            "story.trigger(4)))";
  std::string groups = group;
  for (int added = 0; added < 14; ++added) {
    groups += " and " + group;
  }
  CHECK(errorFor("if " + groups + " then return end")
            .starts_with("line 3: a condition with too many groups of tests"));
  CHECK(errorFor("story.not_an_op(1)").contains("story.not_an_op is not a function"));
  CHECK(errorFor("story.warp_to(1, 2)").contains("takes 3 operands, not 2"));
  CHECK(errorFor("while story.trigger(1) do end").contains("while true do"));
  CHECK(errorFor("local x = 1").contains("a local that does not start"));
  CHECK(errorFor("helper()").contains("not the story API nor a routine"));
  CHECK(errorFor("return routines.missing()").contains("routines.missing is not defined"));
  CHECK(errorFor("return story.delay(1)").contains("does not end the section"));
  CHECK(errorFor("for i = 1, 2 do end").starts_with("line 3:"));
  CHECK(readError("return { script = 1 }").contains("does not return"));
}

TEST_CASE("an if whose right side is a combination reads with its sides swapped") {
  const script::LuaListing module = read(R"lua(local routines = {}
function routines.a()
  if story.trigger(1) and (story.trigger(2) or story.trigger(3)) then
    return story.warp_to(1, 2, 255)
  end
  return
end
return { script = 1, sections = { [1] = routines.a } }
)lua");
  const auto found = std::ranges::find(module.listing.instructions, std::string{"if"},
                                       &script::ListingInstruction::op);
  REQUIRE(found != module.listing.instructions.end());
  REQUIRE(found->conditions.size() == 3);
  const auto triggerOf = [](const script::Condition& condition) {
    return condition.arguments.front().value;
  };
  CHECK(triggerOf(found->conditions[0]) == 2);
  CHECK(found->conditions[1].combine == script::Combine::Or);
  CHECK(triggerOf(found->conditions[1]) == 3);
  CHECK(found->conditions[2].combine == script::Combine::And);
  CHECK(triggerOf(found->conditions[2]) == 1);
}
