#pragma once

#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <ScriptVm.hpp>

#include <sol/sol.hpp>

#include <cstddef>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>

#include "scripting/LuaCallFrame.hpp"
#include "scripting/LuaValues.hpp"

namespace dwe::ui {

// Runs the documents' Lua in the UI's own sandboxed ScriptVm: compiles it, gives each document an
// environment of its own and calls into it, counting the calls that fail by owner.
//
// Lua raises errors with longjmp, which skips C++ destructors. Calls into Lua therefore convert
// their arguments and run inside one lua_pcall (call()).
class ScriptRunner {
public:
  explicit ScriptRunner(script::ScriptVm& vm) : vm_{&vm} {}

  // Compiles Lua source as text in an environment.
  core::Result<sol::protected_function> compile(std::string_view source, std::string_view chunkName,
                                                const sol::environment& environment);

  // Calls a function with the arguments (elements, events, strings, numbers). Only the outermost
  // call gets a fresh instruction budget: a handler that clicks an element or shows a document runs
  // other handlers inside its own call, and those must not refill its budget.
  template <typename... Arguments>
  core::Result<LuaCallResult> call(const LuaCallee& callee, const Arguments&... arguments);

  // call(), logging an error as `ui script <owner> <what>: ...`. Returns whether the function
  // returned true.
  template <typename... Arguments>
  bool run(const LuaCallee& callee, std::string_view owner, std::string_view what,
           const Arguments&... arguments);

  // A fresh environment for a document: copies of the global libraries and of `ui`, and no way back
  // to the globals.
  sol::environment newEnvironment();

  // How many calls run() logged as failed for owners (a document's name, or a script's path) that
  // start with one of the prefixes: an addon's documents, "<id>.", and files, "<its folder>/".
  [[nodiscard]] std::size_t failures(std::span<const std::string_view> ownerPrefixes) const;

private:
  script::ScriptVm* vm_;
  std::map<std::string, std::size_t, std::less<>> failures_;
};

template <typename... Arguments>
core::Result<LuaCallResult> ScriptRunner::call(const LuaCallee& callee,
                                               const Arguments&... arguments) {
  // Nested calls (a document's script calling into another) share the budget of the outermost one.
  const script::ScriptCall scope{*vm_};
  lua_State* state = scope.lua().lua_state();
  const int top = lua_gettop(state);
  scripting::CallFrame<Arguments...> frame{.callee = &callee, .arguments = {arguments...}};
  if (lua_checkstack(state, 2) == 0) {
    return core::fail("the script has no memory left");
  }
  lua_pushcfunction(state, &scripting::trampoline<Arguments...>);
  lua_pushlightuserdata(state, &frame);
  return scripting::protectedCall(state, top);
}

template <typename... Arguments>
bool ScriptRunner::run(const LuaCallee& callee, std::string_view owner, std::string_view what,
                       const Arguments&... arguments) {
  auto result = call(callee, arguments...);
  if (!result) {
    core::logError("ui script {} {}: {}", owner, what, result.error().message);
    ++failures_[std::string{owner}];
    return false;
  }
  return result->returnedTrue;
}

} // namespace dwe::ui
