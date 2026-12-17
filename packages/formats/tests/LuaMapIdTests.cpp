#include <ScriptListing.hpp>
#include <ScriptLuaReader.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace script = dwe::formats::script;

namespace {

constexpr std::string_view CaveModule = R"lua(local story <const> = story
local ENDED <const> = story.ENDED
local routines = {}

function routines.cave()
  story.warp_to("my_mod:cave", 2, 255)
  return ENDED
end

return { script = 1, sections = { [5] = routines.cave } }
)lua";

const std::vector<std::string> MapIdMaps{"start", "", "my_mod:cave"};

std::string withMap(std::string_view map) {
  std::string code{CaveModule};
  code.replace(code.find("my_mod:cave"), std::string_view{"my_mod:cave"}.size(), map);
  return code;
}

} // namespace

TEST_CASE("a warp names its map by id when the reader has the maps' numbers") {
  const auto module = script::readLuaModule(CaveModule, nullptr, {}, MapIdMaps);
  REQUIRE_MESSAGE(module.has_value(), module.error().message);
  const auto& instructions = module->listing.instructions;
  const auto warp =
      std::ranges::find(instructions, std::string_view{"warp_to"}, &script::ListingInstruction::op);
  REQUIRE(warp != instructions.end());
  const auto screen =
      std::ranges::find(warp->arguments, std::string_view{"screen"}, &script::Argument::name);
  REQUIRE(screen != warp->arguments.end());
  CHECK(screen->value == 2);
}

TEST_CASE("a map id is refused without the maps' numbers and when no pack has the map") {
  const auto unnumbered = script::readLuaModule(CaveModule);
  REQUIRE_FALSE(unnumbered.has_value());
  CHECK(unnumbered.error().message.contains("not a number"));
  for (const std::string_view map : {"my_mod:hut", ""}) {
    CAPTURE(map);
    const auto unknown = script::readLuaModule(withMap(map), nullptr, {}, MapIdMaps);
    REQUIRE_FALSE(unknown.has_value());
    CHECK(unknown.error().message.contains("no pack has"));
  }
}
