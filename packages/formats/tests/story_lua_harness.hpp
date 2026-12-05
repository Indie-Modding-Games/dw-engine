#pragma once

// Runs an event script two ways and records what each does, for the Lua emitter's parity tests: the
// listing with a reference interpreter that follows script_interp.c (tickScript,
// scriptIfInstruction, scriptInstruction10to27), and the emitted Lua module in a Lua state with a
// fake `story` API. Both read the same fixed world and the same selection picks, and give the calls
// they made in order ("play_sound(1,2)") and how the run ended.

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "StoryReferenceRun.hpp"
#include "StoryWorld.hpp"

namespace story_lua {

// ---- the module in Lua

// The fake `story` API: the reads answer from `world`, every other function records its call.
// jump_to_file, warp_to and teleport end the script, as the runtime's do.
inline constexpr std::string_view FakeStory = R"lua(
local world, limit = ...
local events = {}
local picked = 0
local function record(name, ...)
  if #events >= limit then error("limit", 0) end
  local parts = {}
  for index = 1, select("#", ...) do parts[index] = tostring((select(index, ...))) end
  events[#events + 1] = name .. "(" .. table.concat(parts, ",") .. ")"
end
local story = { ENDED = true, PLAYER = 0xFD, PARTNER = 0xFC }
function story.trigger(n) return world.triggers[n] end
function story.var(n) return world.vars[n] end
function story.stat(n) return world.stats[n] end
function story.cards(n) return world.cards[n] end
function story.items(n) return world.items[n] end
function story.knows_move(n) return world.moves[n] end
function story.has_condition(mask) return (world.condition & mask) ~= 0 end
function story.money() return world.money end
-- The «cancel closes the choice» improvement is off: the original's cancel.
function story.cancel_closes_choice() return false end
function story.set_selection(key, count)
  record("set_selection", key, count)
  picked = picked + 1
  return world.picks[picked] % (count + 1)
end
local ends = { jump_to_file = true, warp_to = true, teleport = true }
setmetatable(story, { __index = function(_, name)
  return function(...)
    record(name, ...)
    if ends[name] then return true end
    return nil
  end
end })
story_events = events
return story
)lua";

struct StateCloser {
  void operator()(lua_State* state) const { lua_close(state); }
};
using LuaState = std::unique_ptr<lua_State, StateCloser>;

inline void stopRun(lua_State* state, lua_Debug* /*debug*/) {
  lua_pushliteral(state, "limit");
  lua_error(state);
}

inline void pushArray(lua_State* state, const auto& values) {
  lua_createtable(state, 0, static_cast<int>(values.size()));
  for (std::size_t index = 0; index < values.size(); ++index) {
    if constexpr (std::is_same_v<std::decay_t<decltype(values[index])>, bool>) {
      lua_pushboolean(state, values[index] ? 1 : 0);
    } else {
      lua_pushinteger(state, static_cast<lua_Integer>(values[index]));
    }
    lua_rawseti(state, -2, static_cast<lua_Integer>(index));
  }
}

inline void pushWorld(lua_State* state, const World& world) {
  lua_createtable(state, 0, 9);
  std::vector<bool> triggers = world.triggers;
  lua_createtable(state, 0, static_cast<int>(triggers.size()));
  for (std::size_t index = 0; index < triggers.size(); ++index) {
    lua_pushboolean(state, triggers[index] ? 1 : 0);
    lua_rawseti(state, -2, static_cast<lua_Integer>(index));
  }
  lua_setfield(state, -2, "triggers");
  pushArray(state, world.vars);
  lua_setfield(state, -2, "vars");
  pushArray(state, world.stats);
  lua_setfield(state, -2, "stats");
  pushArray(state, world.cards);
  lua_setfield(state, -2, "cards");
  pushArray(state, world.items);
  lua_setfield(state, -2, "items");
  pushArray(state, world.moves);
  lua_setfield(state, -2, "moves");
  lua_pushinteger(state, world.condition);
  lua_setfield(state, -2, "condition");
  lua_pushinteger(state, world.money);
  lua_setfield(state, -2, "money");
  lua_createtable(state, static_cast<int>(world.picks.size()), 0);
  for (std::size_t index = 0; index < world.picks.size(); ++index) {
    lua_pushinteger(state, world.picks[index]);
    lua_rawseti(state, -2, static_cast<lua_Integer>(index) + 1);
  }
  lua_setfield(state, -2, "picks");
}

// Whether Lua compiles a module, without running it; the message when it does not.
inline std::optional<std::string> compileError(std::string_view code, std::string_view name) {
  LuaState state{luaL_newstate()};
  if (luaL_loadbufferx(state.get(), code.data(), code.size(), std::string{name}.c_str(), "t") !=
      LUA_OK) {
    return std::string{lua_tostring(state.get(), -1)};
  }
  return std::nullopt;
}

// Runs one section of a module: loads the fake API, runs the module and calls sections[section].
inline Outcome runModule(std::string_view code, std::uint16_t section, const World& world,
                         const RunLimits& limits) {
  LuaState owner{luaL_newstate()};
  lua_State* state = owner.get();
  luaL_openlibs(state);
  Outcome outcome;
  if (luaL_loadbufferx(state, FakeStory.data(), FakeStory.size(), "fake story", "t") != LUA_OK) {
    outcome.status = std::string{"fake story: "} + lua_tostring(state, -1);
    return outcome;
  }
  pushWorld(state, world);
  lua_pushinteger(state, static_cast<lua_Integer>(EventLimit));
  if (lua_pcall(state, 2, 1, 0) != LUA_OK) {
    outcome.status = std::string{"fake story: "} + lua_tostring(state, -1);
    return outcome;
  }
  lua_setglobal(state, "story");
  if (luaL_loadbufferx(state, code.data(), code.size(), "module", "t") != LUA_OK ||
      lua_pcall(state, 0, 1, 0) != LUA_OK) {
    outcome.status = std::string{"module: "} + lua_tostring(state, -1);
    return outcome;
  }
  lua_getfield(state, -1, "sections");
  lua_rawgeti(state, -1, section);
  lua_sethook(state, stopRun, LUA_MASKCOUNT, limits.luaInstructions);
  const int status = lua_pcall(state, 0, 1, 0);
  lua_sethook(state, nullptr, 0, 0);
  if (status == LUA_OK) {
    outcome.status = lua_toboolean(state, -1) != 0 ? "ended" : "returned";
  } else {
    const std::string message = lua_tostring(state, -1) != nullptr ? lua_tostring(state, -1) : "";
    outcome.status = message == "limit" || message.contains("stack overflow") ? "cut" : "error";
  }
  lua_settop(state, 0);
  lua_getglobal(state, "story_events");
  const lua_Integer count = luaL_len(state, -1);
  for (lua_Integer index = 1; index <= count; ++index) {
    lua_rawgeti(state, -1, index);
    outcome.events.emplace_back(lua_tostring(state, -1));
    lua_pop(state, 1);
  }
  return outcome;
}

} // namespace story_lua
