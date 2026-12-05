#pragma once

#include <UiValue.hpp>

#include <sol/sol.hpp>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "scripting/LuaValues.hpp"

// How the UI API hands values to Lua. Every function of the API takes its strings as views into
// Lua's own and returns through result(), so no C++ object is alive while Lua may raise.
namespace dwe::ui::scripting {

void pushOne(lua_State* state, const std::string& text);
void pushOne(lua_State* state, const std::optional<std::string>& text);
void pushOne(lua_State* state, const LuaElement& element);
void pushOne(lua_State* state, const UiValue& value);
void pushOne(lua_State* state, const std::vector<std::string>& texts);

// A value a script passes as a UiValue: nothing for anything but a switch, a number or a text.
[[nodiscard]] UiValue toUiValue(const sol::stack_object& value);

template <typename Value>
int pushValue(lua_State* state) {
  pushOne(state, *static_cast<const Value*>(lua_touserdata(state, 1)));
  return 1;
}

// Returns what produce() makes to Lua. The value is pushed in a protected call and destroyed before
// a failed push (no memory left) is raised again, so the longjmp skips no destructor.
template <typename Produce>
sol::stack_object result(lua_State* state, const Produce& produce) {
  bool pushed = false;
  {
    auto value = produce();
    lua_pushcfunction(state, &pushValue<decltype(value)>);
    lua_pushlightuserdata(state, &value);
    pushed = lua_pcall(state, 1, 1, 0) == LUA_OK;
  }
  if (!pushed) {
    lua_error(state);
    std::unreachable();
  }
  return sol::stack_object{state, -1};
}

} // namespace dwe::ui::scripting
