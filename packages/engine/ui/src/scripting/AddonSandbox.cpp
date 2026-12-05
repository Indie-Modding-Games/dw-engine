#include "scripting/AddonSandbox.hpp"

#include <vector>

#include "scripting/ScriptLimits.hpp"
#include "scripting/UiApiBindings.hpp"

namespace dwe::ui {
namespace {

// The names of the functions of the table at a stack index.
std::vector<std::string> functionNames(lua_State* state, int table) {
  std::vector<std::string> functions;
  lua_pushnil(state);
  while (lua_next(state, table) != 0) {
    if (lua_type(state, -2) == LUA_TSTRING && lua_type(state, -1) == LUA_TFUNCTION) {
      functions.emplace_back(lua_tostring(state, -2));
    }
    lua_pop(state, 1);
  }
  return functions;
}

} // namespace

void AddonSandbox::apply(script::ScriptVm& vm, sol::environment& environment,
                         std::span<const std::string> namespaces) {
  const script::ScriptCall scope{vm};
  sol::optional<sol::table> api = environment[std::string{UiTable}];
  if (!api) {
    return;
  }
  (*api)["send"] = [this](std::string_view name, sol::stack_object value, sol::this_state lua) {
    scripting::sendCommand(lua, *host_, name, value, true);
  };
  // The environment's namespaces are its own copies (buildEnvironment): their functions become
  // calls as the addon.
  lua_State* state = scope.lua().lua_state();
  for (const std::string& space : namespaces) {
    sol::optional<sol::table> copy = environment[space];
    if (copy) {
      copy->push();
      wrapFunctions(state);
      lua_pop(state, 1);
    }
  }
}

void AddonSandbox::wrapFunctions(lua_State* state) {
  const int table = lua_gettop(state);
  for (const std::string& function : functionNames(state, table)) {
    lua_getfield(state, table, function.c_str());
    lua_pushlightuserdata(state, this);
    lua_pushcclosure(state, &AddonSandbox::callApiAsAddon, 2);
    lua_setfield(state, table, function.c_str());
  }
}

int AddonSandbox::callApiAsAddon(lua_State* state) {
  auto* self = static_cast<AddonSandbox*>(lua_touserdata(state, lua_upvalueindex(2)));
  const int arguments = lua_gettop(state);
  lua_pushvalue(state, lua_upvalueindex(1));
  lua_insert(state, 1);
  ++self->runningCalls_;
  const int status = lua_pcall(state, arguments, LUA_MULTRET, 0);
  --self->runningCalls_;
  if (status != LUA_OK) {
    return lua_error(state);
  }
  return lua_gettop(state);
}

} // namespace dwe::ui
