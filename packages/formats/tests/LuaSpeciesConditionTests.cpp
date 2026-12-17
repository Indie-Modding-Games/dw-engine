#include <CoreYaml.hpp>
#include <ScriptListing.hpp>
#include <ScriptLuaReader.hpp>
#include <ScriptYaml.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "schema_check.hpp"
#include "script/ScriptMapChanges.hpp"

namespace script = dwe::formats::script;

namespace {

constexpr std::string_view GateModule = R"lua(local story <const> = story
local ENDED <const> = story.ENDED
local routines = {}

function routines.gate()
  if story.recruited("my_mod:pebble") and story.partner_species() ~= "agumon" then
    story.warp_to("my_mod:cave", 2, 255)
  end
  return ENDED
end

return { script = 1, sections = { [5] = routines.gate } }
)lua";

const std::vector<std::string> SpeciesConditionMaps{"start", "", "my_mod:cave"};

std::string replaced(std::string_view from, std::string_view to) {
  std::string code{GateModule};
  code.replace(code.find(from), from.size(), to);
  return code;
}

std::vector<script::Condition> conditionsOf(const script::LuaListing& module) {
  const auto& instructions = module.listing.instructions;
  const auto found = std::ranges::find_if(
      instructions, [](const script::ListingInstruction& i) { return !i.conditions.empty(); });
  REQUIRE(found != instructions.end());
  return found->conditions;
}

} // namespace

TEST_CASE("an if reads story.recruited and story.partner_species() compared with an id") {
  const auto module = script::readLuaModule(GateModule, nullptr, {}, SpeciesConditionMaps);
  REQUIRE_MESSAGE(module.has_value(), module.error().message);
  const auto conditions = conditionsOf(*module);
  REQUIRE(conditions.size() >= 2);
  CHECK(conditions[0].test == script::ConditionTest::Recruited);
  CHECK(conditions[0].species == "my_mod:pebble");
  CHECK(script::argumentNamed(conditions[0].arguments, "negate") == 0);
  CHECK(conditions[1].test == script::ConditionTest::PartnerSpecies);
  CHECK(conditions[1].species == "agumon");
  CHECK(script::argumentNamed(conditions[1].arguments, "negate") == 1);
  const auto yaml = dwe::core::emitYaml(script::conditionToYaml(conditions[1]));
  REQUIRE(yaml.has_value());
  CHECK(yaml->contains("test: partner_species"));
  CHECK(yaml->contains("species: agumon"));
}

TEST_CASE("a not before story.recruited negates it and == compares the partner as is") {
  const auto module = script::readLuaModule(
      replaced(R"(story.recruited("my_mod:pebble") and story.partner_species() ~= "agumon")",
               R"(not story.recruited("my_mod:pebble") and story.partner_species() == "agumon")"),
      nullptr, {}, SpeciesConditionMaps);
  REQUIRE_MESSAGE(module.has_value(), module.error().message);
  const auto conditions = conditionsOf(*module);
  CHECK(script::argumentNamed(conditions[0].arguments, "negate") == 1);
  CHECK(script::argumentNamed(conditions[1].arguments, "negate") == 0);
}

TEST_CASE("a species test that is not an id, or an order compare of the partner, is refused") {
  for (const auto& [from, to, message] :
       {std::tuple{std::string_view{R"(story.recruited("my_mod:pebble"))"},
                   std::string_view{"story.recruited(3)"}, std::string_view{"one species id"}},
        std::tuple{std::string_view{R"(story.partner_species() ~= "agumon")"},
                   std::string_view{R"(story.partner_species() > "agumon")"},
                   std::string_view{"with == or ~="}}}) {
    CAPTURE(to);
    const auto module =
        script::readLuaModule(replaced(from, to), nullptr, {}, SpeciesConditionMaps);
    REQUIRE_FALSE(module.has_value());
    CHECK(module.error().message.contains(message));
  }
}

TEST_CASE("story.set_recruited runs nothing the walk reads, and needs its species id") {
  const std::string marks = replaced(R"(story.warp_to("my_mod:cave", 2, 255))",
                                     "story.set_recruited(\"my_mod:pebble\", false)\n    "
                                     R"(story.warp_to("my_mod:cave", 2, 255))");
  const auto module = script::readLuaModule(marks, nullptr, {}, SpeciesConditionMaps);
  REQUIRE_MESSAGE(module.has_value(), module.error().message);
  CHECK(std::ranges::none_of(module->listing.instructions, [](const script::ListingInstruction& i) {
    return i.op.contains("recruit");
  }));
  const auto bare = script::readLuaModule(
      replaced(R"(story.warp_to("my_mod:cave", 2, 255))", "story.set_recruited()"), nullptr, {},
      SpeciesConditionMaps);
  REQUIRE_FALSE(bare.has_value());
  CHECK(bare.error().message.contains("takes a species id"));
}

TEST_CASE("the 16-bit warp_to goes where it names, as warp_to does") {
  const auto module = script::readLuaModule(replaced("story.warp_to(", "story.warp_to_wide("),
                                            nullptr, {}, SpeciesConditionMaps);
  REQUIRE_MESSAGE(module.has_value(), module.error().message);
  const script::ScriptLookup lookup =
      [&](std::uint16_t id) -> std::optional<script::WalkableScript> {
    if (id != module->script) {
      return std::nullopt;
    }
    return script::WalkableScript{
        .listing = &module->listing, .structured = &module->structured, .offsets = false};
  };
  const auto changes = script::findMapChanges(module->script, 5, lookup);
  REQUIRE_FALSE(changes.empty());
  for (const script::MapChange& change : changes) {
    CHECK(change.screen == 2);
    CHECK(change.exit == 2);
    CHECK_FALSE(change.screenVariable.has_value());
  }
}

TEST_CASE("a script warp of a pack's section past 255 is a valid document") {
  const auto document = dwe::core::parseYaml(R"(warps:
- map: gcan11
  via: other
  section: 768
  to: { map: gcan09, exit: 2 }
  source: { script: 49, section: 768 }
)");
  REQUIRE(document.has_value());
  CHECK(dwe::formats::test::checkAgainstSchema(*document, "script_warps").empty());
}
