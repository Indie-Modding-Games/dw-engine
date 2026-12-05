#include "scripting/ScriptRunner.hpp"

#include <algorithm>

namespace dwe::ui {
namespace {

// getmetatable for documents: the metatables of strings and of the engine's types are shared by
// every document, so scripts only see those of their own tables.
int tableMetatable(lua_State* state) {
  if (lua_type(state, 1) != LUA_TTABLE || lua_getmetatable(state, 1) == 0) {
    lua_pushnil(state);
    return 1;
  }
  // A protected metatable shows its __metatable field instead, as with Lua's own getmetatable.
  luaL_getmetafield(state, 1, "__metatable");
  return 1;
}

// Replaces the table on top of the stack with a shallow copy of it.
void copyTopTable(lua_State* state) {
  const int library = lua_gettop(state);
  lua_newtable(state);
  lua_pushnil(state);
  while (lua_next(state, library) != 0) {
    lua_pushvalue(state, -2);
    lua_insert(state, -2);
    lua_rawset(state, library + 1);
  }
  lua_remove(state, library);
}

// Builds a document's environment: every global, with the tables (the libraries, `ui`) copied, and
// `_G` naming the environment itself.
int buildEnvironment(lua_State* state) {
  lua_newtable(state);
  const int environment = lua_gettop(state);
  lua_pushglobaltable(state);
  const int globals = lua_gettop(state);
  lua_pushnil(state);
  while (lua_next(state, globals) != 0) {
    if (lua_rawequal(state, -1, globals) != 0) {
      lua_pop(state, 1);
      continue;
    }
    if (lua_type(state, -1) == LUA_TTABLE) {
      copyTopTable(state);
    }
    lua_pushvalue(state, -2);
    lua_insert(state, -2);
    lua_rawset(state, environment);
  }
  lua_pop(state, 1);
  lua_pushvalue(state, environment);
  lua_setfield(state, environment, "_G");
  lua_pushcfunction(state, tableMetatable);
  lua_setfield(state, environment, "getmetatable");
  return 1;
}

} // namespace

core::Result<sol::protected_function> ScriptRunner::compile(std::string_view source,
                                                            std::string_view chunkName,
                                                            const sol::environment& environment) {
  // Text only: precompiled bytecode is not checked by Lua and could break out of the sandbox.
  const script::ScriptCall scope{*vm_};
  sol::load_result loaded = scope.lua().load(source, std::string{chunkName}, sol::load_mode::text);
  if (!loaded.valid()) {
    const sol::error error = loaded;
    return core::fail(error.what());
  }
  sol::protected_function function = loaded;
  sol::set_environment(environment, function);
  return function;
}

sol::environment ScriptRunner::newEnvironment() {
  const script::ScriptCall scope{*vm_};
  lua_State* state = scope.lua().lua_state();
  lua_pushcfunction(state, buildEnvironment);
  if (lua_pcall(state, 0, 1, 0) != LUA_OK) {
    lua_pop(state, 1);
    core::logError("ui: no memory left for a document's scripts");
    return sol::environment{scope.lua(), sol::create};
  }
  sol::environment environment{state, -1};
  lua_pop(state, 1);
  return environment;
}

std::size_t ScriptRunner::failures(std::span<const std::string_view> ownerPrefixes) const {
  std::size_t count = 0;
  for (const auto& [owner, failed] : failures_) {
    if (std::ranges::any_of(ownerPrefixes,
                            [&](std::string_view prefix) { return owner.starts_with(prefix); })) {
      count += failed;
    }
  }
  return count;
}

} // namespace dwe::ui
