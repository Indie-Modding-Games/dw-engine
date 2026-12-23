#pragma once

// What the Lua reader tests share: listings prepared from their YAML, the walk's lookup over them
// or over Lua modules read back, and the warps YAML of a walk.

#include <CoreYaml.hpp>
#include <ScriptGuardedWalk.hpp>
#include <ScriptListing.hpp>
#include <ScriptLuaReader.hpp>
#include <ScriptStructuring.hpp>
#include <ScriptWarps.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "CheckedYaml.hpp"
#include "FormatsTestErrors.hpp"

namespace lua_reader {

namespace script = dwe::formats::script;

using dwe::formats::test::errorOf;

struct PreparedYaml {
  script::ScriptListing listing;
  script::StructuredScript structured;
};

inline PreparedYaml prepare(std::string_view yaml) {
  const auto node = dwe::core::parseYaml(yaml);
  REQUIRE_MESSAGE(node.has_value(), errorOf(node));
  auto listing = script::readScriptListing(*node);
  REQUIRE_MESSAGE(listing.has_value(), errorOf(listing));
  auto structured = script::structureScript(*listing);
  REQUIRE_MESSAGE(structured.has_value(), errorOf(structured));
  return {.listing = std::move(*listing), .structured = std::move(*structured)};
}

inline script::ScriptLookup lookupOf(const std::map<std::uint16_t, PreparedYaml>& prepared) {
  return [&prepared](std::uint16_t id) -> std::optional<script::WalkableScript> {
    const auto found = prepared.find(id);
    if (found == prepared.end()) {
      return std::nullopt;
    }
    return script::WalkableScript{.listing = &found->second.listing,
                                  .structured = &found->second.structured};
  };
}

inline script::ScriptLookup lookupOf(const std::map<std::uint16_t, script::LuaListing>& modules) {
  return [&modules](std::uint16_t id) -> std::optional<script::WalkableScript> {
    const auto found = modules.find(id);
    if (found == modules.end()) {
      return std::nullopt;
    }
    return script::WalkableScript{.listing = &found->second.listing,
                                  .structured = &found->second.structured,
                                  .offsets = found->second.offsets};
  };
}

inline const script::ScriptWarpSources sources{
    .talks = [](std::uint16_t map, std::uint16_t section) { return map == 5 && section == 3; },
    .transport = {{.map = 15, .exit = 9, .trigger = 300, .cost = 1000}}};

inline std::optional<std::string> mapNameOf(std::uint16_t map) {
  if (map == 5) {
    return "room_a";
  }
  return map >= 7 && map <= 15 ? std::optional{std::format("room_{}", map)} : std::nullopt;
}

inline std::string warpsYaml(const script::ScriptLookup& lookup) {
  const auto document =
      script::scriptWarpsToYaml(script::findScriptWarps(lookup, sources), lookup, &mapNameOf);
  return yaml_check::checkedYaml(document, "script_warps");
}

// A hand-written module: a map's MAPHEAD section and its own script.
inline constexpr std::string_view HandMapHead = R"lua(local story <const> = story
local ENDED <const> = story.ENDED
local routines = {}

function routines.room()
  story.set_script(1, 5)
  return ENDED
end

return { script = 0, sections = { [0x0005] = routines.room } }
)lua";

// A module whose section 51 leads to room 7.
inline constexpr std::string_view StepModule7 = R"lua(local story <const> = story
local routines = {}

function routines.step()
  return story.warp_to(7, 2, 255)
end

return { script = 1, sections = { [51] = routines.step } }
)lua";

inline script::LuaListing read(std::string_view code, const script::LuaLineMap* lines = nullptr) {
  auto module = script::readLuaModule(code, lines);
  REQUIRE_MESSAGE(module.has_value(), errorOf(module));
  return std::move(*module);
}

inline std::string readError(std::string_view code) {
  const auto module = script::readLuaModule(code);
  REQUIRE_FALSE(module.has_value());
  return module.error().message;
}

inline std::string handWarps(std::string_view mapScript) {
  std::map<std::uint16_t, script::LuaListing> modules;
  modules.emplace(script::MapHeadScript, read(HandMapHead));
  modules.emplace(1, read(mapScript));
  return warpsYaml(lookupOf(modules));
}

} // namespace lua_reader
