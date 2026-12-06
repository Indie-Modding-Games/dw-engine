#pragma once

#include <sol/sol.hpp>

#include <string_view>

// The checks the UI API's functions make of what a script passes. They raise Lua errors, which
// unwind with longjmp: only plain values may be alive in their callers.
namespace dwe::ui::scripting {

// Raises a Lua error after the script position, as luaL_error does.
[[noreturn]] void raise(lua_State* state, const char* message);

// The same for a command an addon may not send, naming it.
[[noreturn]] void raiseRefusedCommand(lua_State* state, std::string_view name);

// Raises when a name (element id, class, document, command, setting) is longer than MaxScriptName.
void checkName(lua_State* state, std::string_view name);

// Raises when a text is longer than MaxScriptText.
void checkText(lua_State* state, std::string_view text);

// Whether an attribute is one RmlUi turns into an event listener (onclick, onkeydown...), in any
// case.
[[nodiscard]] bool isEventAttribute(std::string_view name);

} // namespace dwe::ui::scripting
