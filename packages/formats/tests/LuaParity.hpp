#pragma once

// Converts a listing to Lua and checks that its sections run in Lua as the listing runs in the
// reference interpreter (story_lua_harness.hpp), for the Lua emitter tests.

#include <ScriptListing.hpp>
#include <ScriptLuaEmitter.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "story_lua_harness.hpp"

namespace lua_parity {

using dwe::formats::script::LuaModule;
using dwe::formats::script::LuaModuleName;
using dwe::formats::script::ScriptListing;

inline const LuaModuleName testName{
    .script = 900, .source = "script/dg/900", .textSource = "story_900"};

// The module a conversion gave, which the test requires to exist and to compile.
inline LuaModule compiled(dwe::core::Result<LuaModule> module) {
  REQUIRE_MESSAGE(module.has_value(), (module ? std::string{} : module.error().message));
  const auto error = story_lua::compileError(module->code, "module");
  REQUIRE_MESSAGE(!error.has_value(), error.value_or(""), "\n", module->code);
  return std::move(*module);
}

inline LuaModule convert(const ScriptListing& listing) {
  return compiled(dwe::formats::script::convertScriptToLua(listing, testName));
}

inline bool hasJumpStatement(std::string_view code) {
  static const std::regex jumpWord{R"(\bgoto\b)"};
  return std::regex_search(code.begin(), code.end(), jumpWord);
}

// A listing converts, and its section 0xFE runs in Lua until an error() whose message has
// `message`.
inline void checkRaises(const ScriptListing& listing, std::string_view message) {
  const LuaModule module = convert(listing);
  CHECK_MESSAGE(module.code.contains(message), module.code);
  const auto outcome =
      story_lua::runModule(module.code, 0xFE, story_lua::randomWorld(1), story_lua::FastLimits);
  CHECK_MESSAGE(outcome.status == "error", story_lua::describe(outcome));
}

// Every section of a listing runs in Lua as it runs in the reference interpreter, for `seeds`
// worlds.
inline void checkRunsLikeTheListing(const ScriptListing& listing, const LuaModule& module,
                                    std::uint32_t seeds,
                                    const story_lua::RunLimits& limits = story_lua::FullLimits) {
  std::set<std::uint16_t> ids;
  for (const auto& section : listing.sections) {
    CAPTURE(section.id);
    // A later section with an id already seen is never run by its id (getScriptSection takes the
    // first).
    if (!ids.insert(section.id).second) {
      continue;
    }
    for (std::uint32_t seed = 1; seed <= seeds; ++seed) {
      CAPTURE(seed);
      const story_lua::World world = story_lua::randomWorld(seed);
      const std::size_t entry =
          listing.indexAt(section.entry).value_or(listing.instructions.size());
      REQUIRE(entry < listing.instructions.size());
      const auto expected =
          story_lua::runReference(listing, entry, world, testName.textSource, limits);
      const auto actual = story_lua::runModule(module.code, section.id, world, limits);
      const bool same = story_lua::sameRun(actual, expected, limits);
      CHECK_MESSAGE(same, "expected ", story_lua::describe(expected), "\nactual   ",
                    story_lua::describe(actual), "\n", module.code);
      if (!same) {
        return;
      }
    }
  }
}

} // namespace lua_parity
