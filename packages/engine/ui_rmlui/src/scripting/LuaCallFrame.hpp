#pragma once

#include <CoreError.hpp>
#include <UiValue.hpp>

#include <sol/sol.hpp>

#include <span>
#include <string>
#include <string_view>
#include <tuple>

#include "scripting/LuaValues.hpp"

// One protected call into Lua (ScriptRunner::call): the callee and its arguments are pushed inside
// the lua_pcall, so an error raised while pushing unwinds to it and skips no C++ destructor.
namespace dwe::ui::scripting {

// The argument pack of one call, read by the trampoline inside the protected call.
template <typename... Arguments>
struct CallFrame {
  const LuaCallee* callee;
  std::tuple<const Arguments&...> arguments;
};

// Pushes the callee: true when there is a function to call.
bool pushCallee(lua_State* state, const LuaCallee& callee);

void pushArgument(lua_State* state, const LuaElement& element);
void pushArgument(lua_State* state, const LuaEvent& event);
void pushArgument(lua_State* state, std::string_view text);
void pushArgument(lua_State* state, double number);
void pushArgument(lua_State* state, std::span<const std::string> texts);
void pushArgument(lua_State* state, const UiArguments& arguments);

// Runs a pushed function and its arguments protected; afterwards the stack is back to `top`.
core::Result<LuaCallResult> protectedCall(lua_State* state, int top);

template <typename... Arguments>
int trampoline(lua_State* state) {
  // Only plain pointers are alive here: an error raised while pushing unwinds to protectedCall's
  // lua_pcall.
  const auto* frame = static_cast<const CallFrame<Arguments...>*>(lua_touserdata(state, 1));
  if (!pushCallee(state, *frame->callee)) {
    lua_pushboolean(state, 0);
    lua_pushboolean(state, 0);
    return 2;
  }
  const int function = lua_gettop(state);
  std::apply([state](const auto&... argument) { (pushArgument(state, argument), ...); },
             frame->arguments);
  lua_call(state, lua_gettop(state) - function, 1);
  lua_pushboolean(state, 1);
  lua_insert(state, -2);
  return 2;
}

} // namespace dwe::ui::scripting
