#include "scripting/LuaCallFrame.hpp"

#include <UiHostTypes.hpp>

#include "scripting/LuaPush.hpp"

namespace dwe::ui::scripting {

bool pushCallee(lua_State* state, const LuaCallee& callee) {
  if (callee.function != nullptr) {
    callee.function->push(state);
    return true;
  }
  callee.environment->push(state);
  lua_pushlstring(state, callee.name.data(), callee.name.size());
  const bool found = lua_rawget(state, -2) == LUA_TFUNCTION;
  lua_remove(state, -2);
  if (!found) {
    lua_pop(state, 1);
  }
  return found;
}

void pushArgument(lua_State* state, const LuaElement& element) {
  pushOne(state, element);
}

void pushArgument(lua_State* state, const LuaEvent& event) {
  sol::stack::push(state, event);
}

void pushArgument(lua_State* state, std::string_view text) {
  lua_pushlstring(state, text.data(), text.size());
}

void pushArgument(lua_State* state, double number) {
  lua_pushnumber(state, number);
}

void pushArgument(lua_State* state, std::span<const std::string> texts) {
  luaL_checkstack(state, static_cast<int>(texts.size()), "too many arguments");
  for (const std::string& text : texts) {
    pushArgument(state, std::string_view{text});
  }
}

void pushArgument(lua_State* state, const UiArguments& arguments) {
  lua_createtable(state, 0, static_cast<int>(arguments.size()));
  for (const auto& [name, value] : arguments) {
    lua_pushlstring(state, name.data(), name.size());
    pushOne(state, value);
    lua_rawset(state, -3);
  }
}

Result<LuaCallResult> protectedCall(lua_State* state, int top) {
  // ScriptRunner::call holds the ScriptCall that gives this its budget.
  if (lua_pcall(state, 1, 2, 0) != LUA_OK) {
    std::string message = lua_type(state, -1) == LUA_TSTRING
                              ? std::string{lua_tostring(state, -1)}
                              : std::string{"the script raised a value that is not a text"};
    lua_settop(state, top);
    return fail(std::move(message));
  }
  const LuaCallResult called{
      .called = lua_toboolean(state, -2) != 0,
      .returnedTrue = lua_type(state, -1) == LUA_TBOOLEAN && lua_toboolean(state, -1) != 0,
  };
  lua_settop(state, top);
  return called;
}

} // namespace dwe::ui::scripting
