#pragma once

#include <ApiRegistry.hpp>

#include <string>
#include <variant>

struct lua_State;

// What the engine's Lua bindings share for the Lua stack, the UI's included. They may raise Lua
// errors, so they run inside protected calls.
namespace dwe::script {

// Pushes an API value: nil, a boolean, an integer, a number or a text.
void pushApiValue(lua_State* state, const ApiValue& value);

// The value at a place of the stack, a number always as a double; nothing for a table or a
// function.
[[nodiscard]] std::variant<std::monostate, bool, double, std::string> plainValueAt(lua_State* state,
                                                                                   int index);

// Replaces the table on top of the stack with a shallow copy of it.
void copyTopTable(lua_State* state);

} // namespace dwe::script
