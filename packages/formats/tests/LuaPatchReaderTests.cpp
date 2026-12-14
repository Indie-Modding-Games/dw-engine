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
using lua_reader::HandMapHead;
using lua_reader::lookupOf;
using lua_reader::read;
using lua_reader::warpsYaml;

// The module has its own at_0100 and a routine named as patch 1's copy would be.
constexpr std::string_view PrivateModule = R"lua(local story <const> = story
local ENDED <const> = story.ENDED
local routines = {}

function routines.step()
  return routines.at_0100()
end

function routines.door()
  return routines.at_0100()
end

function routines.at_0100()
  return story.warp_to(7, 2, 255)
end

function routines.patch1_at_0100()
  return ENDED
end

return { script = 1, sections = { [51] = routines.step, [52] = routines.door,
                                   [53] = routines.patch1_at_0100 } }
)lua";

// Both patches copy at_0100; the first one's leads to room 8, the second one's to room 9.
constexpr std::string_view FirstPrivatePatch = R"lua(local story <const> = story
local ENDED <const> = story.ENDED

local routines = {}

function routines.at_0100()
  if story.trigger(5) then
    return routines.tail()
  end
  return story.warp_to(8, 1, 255)
end

function routines.tail()
  story.set_trigger(6)
  return story.ENDED
end

return { script = 1, sections = {
  [51] = function(original)
    if story.trigger(4) then
      return original()
    end
    return routines.at_0100()
  end,
} }
)lua";

constexpr std::string_view SecondPrivatePatch = R"lua(local routines = {}
function routines.at_0100()
  return story.warp_to(9, 0, 255)
end
return { script = 1, sections = { [52] = function() return routines.at_0100() end } }
)lua";

constexpr std::string_view BrokenPrivatePatch = R"lua(local routines = {}

function routines.at_0100()
  story.not_an_op(1)
  return
end
return { script = 1, sections = { [51] = function() return routines.at_0100() end } }
)lua";

script::LuaPatch readPatch(std::string_view code, std::string name) {
  auto patch = script::readLuaPatch(code, std::move(name));
  REQUIRE_MESSAGE(patch.has_value(), errorOf(patch));
  return std::move(*patch);
}

// The module composed with both patches.
script::ComposedLuaModule composedPrivate() {
  const std::vector<script::LuaPatch> patches{
      readPatch(FirstPrivatePatch, "first:story/patches/a.lua"),
      readPatch(SecondPrivatePatch, "second:story/patches/b.lua")};
  auto composed = script::composeLuaPatches(PrivateModule, 1, patches);
  REQUIRE_MESSAGE(composed.has_value(), errorOf(composed));
  return std::move(*composed);
}

} // namespace

TEST_CASE("story patches compose into the module, the last one winning a section") {
  constexpr std::string_view Module = R"lua(local story <const> = story
local ENDED <const> = story.ENDED
local routines = {}

function routines.step()
  return story.warp_to(7, 2, 255)
end

function routines.door()
  return story.warp_to(8, 1, 255)
end

return { script = 1, sections = { [51] = routines.step, [52] = routines.door } }
)lua";
  // The low patch gives section 51 and 53; the high one takes 51 back, wrapping the original.
  const auto low = script::readLuaPatch(R"lua(local story <const> = story
return { script = 1, sections = {
  [51] = function() return story.warp_to(9, 0, 255) end,
  [53] = function()
    story.set_trigger(4)
    return story.ENDED
  end,
} }
)lua",
                                        "low:story/patches/a.lua");
  REQUIRE_MESSAGE(low.has_value(), errorOf(low));
  const auto high = script::readLuaPatch(R"lua(return { script = 1, sections = {
  [51] = function(original)
    if story.trigger(10) then
      return story.warp_to(9, 3, 255)
    end
    return original()
  end,
} }
)lua",
                                         "high:story/patches/b.lua");
  REQUIRE_MESSAGE(high.has_value(), errorOf(high));
  CHECK(high->script == 1);
  REQUIRE(high->sections.size() == 1);
  CHECK(high->sections[0].pieces.size() == 2);
  CHECK(high->sections[0].line == 2);

  const std::vector<script::LuaPatch> patches{*low, *high};
  const auto composed = script::composeLuaPatches(Module, 1, patches);
  REQUIRE_MESSAGE(composed.has_value(), errorOf(composed));
  CHECK(composed->code.contains("function routines.patch_0033()"));
  CHECK(composed->code.contains("return routines.step()"));
  CHECK(composed->code.contains("    [0x0033] = routines.patch_0033,\n"
                                "    [0x0034] = routines.door,\n"
                                "    [0x0035] = routines.patch_0035,\n"));
  const auto module = script::readLuaModule(composed->code);
  REQUIRE_MESSAGE(module.has_value(), composed->located(errorOf(module)));
  CHECK(module->script == 1);
  CHECK(module->listing.sections.size() == 3);

  // A script no module has: the patches give it whole.
  const std::vector<script::LuaPatch> lowOnly{*low};
  const auto alone = script::composeLuaPatches(std::nullopt, 1, lowOnly);
  REQUIRE_MESSAGE(alone.has_value(), errorOf(alone));
  CHECK(script::readLuaModule(alone->code).has_value());
  // ...but the original of a section it does not have cannot be called.
  const std::vector<script::LuaPatch> highOnly{*high};
  CHECK(errorOf(script::composeLuaPatches(std::nullopt, 1, highOnly))
            .starts_with("high:story/patches/b.lua:2: section 0x0033 calls the original"));
}

TEST_CASE("a rewrite takes the module's section and a wrapping patch's original() runs it") {
  constexpr std::string_view Module = R"lua(local story <const> = story
local routines = {}

function routines.step()
  return story.warp_to(7, 2, 255)
end

return { script = 1, sections = { [51] = routines.step } }
)lua";
  // The rewrite comes later in the stack, the wrapper still goes over it.
  const auto wrapper = script::readLuaPatch(R"lua(return { script = 1, sections = {
  [51] = function(original)
    story.set_trigger(4)
    return original()
  end,
} }
)lua",
                                            "fixes:story/patches/a.lua");
  REQUIRE_MESSAGE(wrapper.has_value(), errorOf(wrapper));
  const auto rewrite = script::readLuaPatch(R"lua(return { script = 1, rewrites = {
  [51] = function() return story.warp_to(9, 0, 255) end,
} }
)lua",
                                            "story:story/patches/b.lua");
  REQUIRE_MESSAGE(rewrite.has_value(), errorOf(rewrite));
  CHECK(rewrite->sections.empty());
  REQUIRE(rewrite->rewrites.size() == 1);
  const std::vector<script::LuaPatch> patches{*wrapper, *rewrite};
  const auto composed = script::composeLuaPatches(Module, 1, patches);
  REQUIRE_MESSAGE(composed.has_value(), errorOf(composed));
  CHECK(composed->code.contains("function routines.patch_0033() return story.warp_to(9, 0, 255)"));
  CHECK(composed->code.contains("return routines.patch_0033()"));
  CHECK(composed->code.contains("    [0x0033] = routines.patch_0033_,\n"));
  CHECK(script::readLuaModule(composed->code).has_value());

  CHECK(errorOf(script::readLuaPatch(R"lua(return { script = 1, rewrites = {
  [51] = function(original) return original() end,
} }
)lua",
                                     "story:story/patches/c.lua"))
            .contains("a rewrite has no original"));
}

TEST_CASE("a story patch the walk cannot follow is an error that names the patch and its line") {
  const auto patchError = [](std::string_view code) {
    return errorOf(script::readLuaPatch(code, "my_mod:story/patches/p.lua"));
  };
  CHECK(patchError("local helper = 1\nreturn { script = 1, sections = {} }")
            .starts_with("my_mod:story/patches/p.lua:1: a local at the top of a patch"));
  CHECK(patchError("return { script = 1, sections = {\n  [1] = function(original)\n"
                   "    local run = original\n  end,\n} }")
            .starts_with("my_mod:story/patches/p.lua:3: original used other than as original()"));
  CHECK(patchError("return { script = 1, sections = { [1] = routines.a } }")
            .contains("a section that is not [<id>] = function(original) ... end"));
  CHECK(patchError("return { script = 1 }").contains("does not return"));
  CHECK(patchError("return { script = 1, sections = { [1] = function() if x then end } }")
            .contains("does not end"));

  // Code the module reader cannot follow inside a section: its error names the patch's line.
  const auto wrap = script::readLuaPatch(R"lua(return { script = 1, sections = {
  [1] = function(original)
    story.set_var(5, 1)
    local result = original()
    return result
  end,
} }
)lua",
                                         "my_mod:story/patches/wrap.lua");
  REQUIRE_MESSAGE(wrap.has_value(), errorOf(wrap));
  const std::vector<script::LuaPatch> patches{*wrap};
  const auto composed =
      script::composeLuaPatches("local routines = {}\nfunction routines.a()\n  return\nend\n"
                                "return { script = 1, sections = { [1] = routines.a } }\n",
                                1, patches);
  REQUIRE_MESSAGE(composed.has_value(), errorOf(composed));
  const auto module = script::readLuaModule(composed->code);
  REQUIRE_FALSE(module.has_value());
  CHECK(composed->located(module.error().message).starts_with("my_mod:story/patches/wrap.lua:4: "));
}

TEST_CASE("a patch's private routines read with their names and lines") {
  const script::LuaPatch first = readPatch(FirstPrivatePatch, "first:story/patches/a.lua");
  REQUIRE(first.routines.size() == 2);
  CHECK(first.routines[0].name == "at_0100");
  CHECK(first.routines[0].line == 6);
  CHECK(first.routines[1].name == "tail");
}

TEST_CASE("a patch's private routines compose under names that clash with no other routine") {
  const script::ComposedLuaModule composed = composedPrivate();
  // The module's patch1_at_0100 keeps its name; the first patch's copy takes an underscore.
  CHECK(composed.code.contains("function routines.patch1_at_0100_()"));
  CHECK(composed.code.contains("return routines.patch1_tail()"));
  CHECK(composed.code.contains("function routines.patch2_at_0100()"));
  CHECK(composed.code.contains("return routines.patch1_at_0100_()\n"));
  CHECK(composed.code.contains("return routines.step()"));
  CHECK(composed.code.contains("function routines.patch_0034() return routines.patch2_at_0100()"));
  const auto module = script::readLuaModule(composed.code);
  REQUIRE_MESSAGE(module.has_value(), composed.located(errorOf(module)));
  CHECK(module->listing.sections.size() == 3);
}

TEST_CASE("the walk follows the warps in a patch's private routines") {
  const script::ComposedLuaModule composed = composedPrivate();
  const auto module = script::readLuaModule(composed.code);
  REQUIRE_MESSAGE(module.has_value(), composed.located(errorOf(module)));
  // Room 8 behind 51, room 9 behind 52, and the module's room 7 only through 51's original.
  std::map<std::uint16_t, script::LuaListing> modules;
  modules.emplace(script::MapHeadScript, read(HandMapHead));
  modules.emplace(1, *module);
  const std::string yaml = warpsYaml(lookupOf(modules));
  CHECK(yaml.contains("    map: room_7\n"));
  CHECK(yaml.contains("    map: room_8\n"));
  CHECK(yaml.contains("    map: room_9\n"));
}

TEST_CASE("an error in a patch's private routine names the patch's line") {
  const std::vector<script::LuaPatch> brokenOnly{
      readPatch(BrokenPrivatePatch, "broken:story/patches/c.lua")};
  const auto brokenComposed = script::composeLuaPatches(PrivateModule, 1, brokenOnly);
  REQUIRE_MESSAGE(brokenComposed.has_value(), errorOf(brokenComposed));
  const auto brokenModule = script::readLuaModule(brokenComposed->code);
  REQUIRE_FALSE(brokenModule.has_value());
  CHECK(brokenComposed->located(brokenModule.error().message)
            .starts_with("broken:story/patches/c.lua:4: "));
}

TEST_CASE("a patch reaches only its own routines, and says so with its line") {
  const auto patchError = [](std::string_view code) {
    return errorOf(script::readLuaPatch(code, "my_mod:story/patches/p.lua"));
  };
  // The module's routines are out of the patch's reach.
  CHECK(patchError("return { script = 1, sections = {\n  [1] = function()\n"
                   "    return routines.at_0100()\n  end,\n} }")
            .starts_with("my_mod:story/patches/p.lua:3: routines.at_0100 is not defined in the "
                         "patch"));
  CHECK(patchError("local routines = {}\nfunction routines.a()\n  return routines.b()\nend\n"
                   "return { script = 1, sections = { [1] = function() return routines.a() end "
                   "} }")
            .starts_with("my_mod:story/patches/p.lua:3: routines.b is not defined in the patch"));
  CHECK(patchError("function routines.a() end\nreturn { script = 1, sections = {} }")
            .starts_with("my_mod:story/patches/p.lua:1: a function at the top of a patch before"));
  CHECK(patchError("local routines = {}\nlocal routines = {}\nreturn { script = 1, sections = {} }")
            .starts_with("my_mod:story/patches/p.lua:2: local routines twice"));
  CHECK(patchError("local routines = {}\nfunction routines.a(x) end\n"
                   "return { script = 1, sections = {} }")
            .contains("a routine of the patch with parameters"));
  CHECK(patchError("local routines = {}\nfunction routines.a() end\nfunction routines.a() end\n"
                   "return { script = 1, sections = {} }")
            .starts_with("my_mod:story/patches/p.lua:3: routines.a is defined twice"));
  CHECK(patchError("local routines = {}\nfunction routines.a()\n  if x then\nend\n"
                   "return { script = 1, sections = {} }")
            .contains("a routine's function that does not end"));
}

TEST_CASE("a patch's named numbers read as the numbers, in its sections and its routines") {
  // As the game pack's patches name an improvement and a species (whamon_water_136.lua).
  const auto patch = script::readLuaPatch(R"lua(local story <const> = story
local Improvement <const> = 2
local Whamon <const> = 0x05
local Below <const> = -1
local routines = {}

function routines.ask()
  story.set_var(254, Improvement) -- var, value
  story.call_routine(261)
end

return { script = 1, sections = {
  [1] = function(original)
    routines.ask()
    if story.var(254) == 1 then
      story.spawn_npc(Whamon, 0, 0) -- species, slot, autotalk
    end
    story.set_var(Improvement, Below)
    return original()
  end,
} }
)lua",
                                          "game:story/patches/named.lua");
  REQUIRE_MESSAGE(patch.has_value(), errorOf(patch));
  REQUIRE(patch->sections.size() == 1);
  CHECK(patch->sections[0].pieces[0].contains("story.spawn_npc(5, 0, 0)"));
  CHECK(patch->sections[0].pieces[0].contains("story.set_var(2, -1)"));
  REQUIRE(patch->routines.size() == 1);
  CHECK(patch->routines[0].body.contains("story.set_var(254, 2)"));
  // A local that is not constant, or names no number, is still out of the walk's reach.
  CHECK(errorOf(script::readLuaPatch("local Count = 2\nreturn { script = 1, sections = {} }",
                                     "my_mod:story/patches/p.lua"))
            .contains("a local at the top of a patch"));
}
